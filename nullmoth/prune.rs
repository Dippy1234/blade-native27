
// SPDX-License-Identifier: LGPL-3.0-or-later (a change to metal2vulkan by Anees Iqbal)
/// Before the helpers of a very large module are copied into one another: branches whose condition the function constants
/// settle are taken, blocks nothing leads to and functions nothing calls go. Everything else stays letter for letter.
/// None when nothing changes. (Blade Native 27: a matrix kernel of MPS has 230 functions and 19 MB, 5 of them alive.)
fn prune_settled_branches(san_ll: &str) -> Option<String> {
    let globals = crate::meta::static_init_foldable_global_values(san_ll);
    if globals.is_empty() {
        return None;
    }
    let mut items = parse_items(san_ll)?;
    let mut changed = false;
    for item in &mut items {
        let Item::Func(f) = item else { continue };
        let Some(sig) = parse_def_header(&f.header) else { continue };
        if sig.static_initializer {
            continue;
        }
        if let Some(body) = prune_settled_body(&sig.params, &f.body, &globals) {
            f.body = body;
            changed = true;
        }
    }
    changed.then(|| render(&drop_dead_internal_functions(items), san_ll.ends_with('\n')))
}

fn settled_int(token: &str, width: u32, known: &HashMap<String, u64>) -> Option<u64> {
    let token = token.trim();
    let mask = if width >= 64 { u64::MAX } else { (1u64 << width) - 1 };
    match token {
        "true" => Some(1),
        "false" => Some(0),
        _ if token.starts_with('%') => known.get(token).copied(),
        _ => token.parse::<i128>().ok().map(|value| value as u64 & mask),
    }
}

/// `i32 %a, %b` as width and the first tokens, metadata behind them dropped.
fn int_operands(text: &str) -> Option<(u32, Vec<&str>)> {
    let (ty, rest) = text.trim().split_once(' ')?;
    let width = ty.strip_prefix('i')?.parse::<u32>().ok().filter(|width| *width <= 64)?;
    Some((width, rest.split(',').map(str::trim).filter(|part| !part.starts_with('!')).collect()))
}

fn settled_result(rhs: &str, known: &HashMap<String, u64>, globals: &HashMap<String, crate::meta::StaticIntValue>) -> Option<u64> {
    let (op, rest) = rhs.split_once(' ')?;
    match op {
        "load" => {
            let (ty, rest) = rest.split_once(", ptr addrspace(2) ")?;
            let width = ty.strip_prefix('i')?.parse::<u32>().ok().filter(|width| *width <= 32)?;
            let global = rest.split(',').next()?.trim();
            match globals.get(global)? {
                crate::meta::StaticIntValue::Scalar(value) => settled_int(&value.to_string(), width, known),
                _ => None,
            }
        }
        "icmp" => {
            let (predicate, rest) = rest.split_once(' ')?;
            let (width, operands) = int_operands(rest)?;
            let [a, b] = operands[..] else { return None };
            let (a, b) = (settled_int(a, width, known), settled_int(b, width, known));
            if b == Some(0) && predicate == "ult" { return Some(0) }
            if b == Some(0) && predicate == "uge" { return Some(1) }
            let (a, b) = (a?, b?);
            Some(u64::from(match predicate {
                "eq" => a == b,
                "ne" => a != b,
                "ult" => a < b,
                "ule" => a <= b,
                "ugt" => a > b,
                "uge" => a >= b,
                _ => return None,
            }))
        }
        "and" | "or" | "xor" => {
            let (width, operands) = int_operands(rest.strip_prefix("disjoint ").unwrap_or(rest))?;
            let [a, b] = operands[..] else { return None };
            let (a, b) = (settled_int(a, width, known), settled_int(b, width, known));
            match (op, a, b) {
                ("and", Some(0), _) | ("and", _, Some(0)) => Some(0),
                ("or", Some(1), _) | ("or", _, Some(1)) if width == 1 => Some(1),
                ("and", Some(a), Some(b)) => Some(a & b),
                ("or", Some(a), Some(b)) => Some(a | b),
                ("xor", Some(a), Some(b)) => Some(a ^ b),
                _ => None,
            }
        }
        "zext" | "trunc" => {
            let (from, to) = rest.split_once(" to ")?;
            let (from_width, operands) = int_operands(from)?;
            let to = to.split(',').next()?.trim().strip_prefix('i')?.parse::<u32>().ok().filter(|width| *width <= 64)?;
            let [value] = operands[..] else { return None };
            let value = settled_int(value, from_width, known)?;
            Some(if to >= 64 { value } else { value & ((1u64 << to) - 1) })
        }
        "select" => {
            let (condition, rest) = rest.strip_prefix("i1 ")?.split_once(',')?;
            let (a, b) = rest.split_once(',')?;
            let arm = if settled_int(condition, 1, known)? != 0 { a } else { b };
            let (width, operands) = int_operands(arm.split(", !").next()?)?;
            settled_int(operands.first()?, width, known)
        }
        _ => None,
    }
}

fn prune_settled_body(
    params: &[String],
    body: &[String],
    globals: &HashMap<String, crate::meta::StaticIntValue>,
) -> Option<Vec<String>> {
    // blocks: name and the lines from the label to the terminator
    let mut blocks: Vec<(String, Vec<String>)> = Vec::new();
    let mut names = HashSet::default();
    let first = implicit_entry_block_id(params, body);
    for line in body {
        if let Some(name) = block_label_id(line) {
            blocks.push((name.to_string(), vec![line.clone()]));
        } else if let Some((_, lines)) = blocks.last_mut() {
            lines.push(line.clone());
        } else if line.trim().is_empty() || line.trim_start().starts_with(';') {
            continue;
        } else {
            blocks.push((first.clone()?, vec![line.clone()]));
        }
    }
    if blocks.len() < 2 || !blocks.iter().all(|(name, _)| names.insert(name.clone())) {
        return None;
    }
    let mut known: HashMap<String, u64> = HashMap::default();
    for _ in 0..2 {
        for (_, lines) in &blocks {
            for line in lines {
                let Some((result, rhs)) = line.trim().split_once(" = ") else { continue };
                if result.starts_with('%') {
                    if let Some(value) = settled_result(rhs, &known, globals) {
                        known.insert(result.to_string(), value);
                    }
                }
            }
        }
    }
    // a quoted or otherwise unusual name: the function stays as it is
    let label = |text: &str| -> Option<String> {
        let name = text.trim().strip_prefix("label %")?;
        let name = name.split([',', ' ', ']']).next()?;
        (!name.is_empty() && name.chars().all(is_name_char)).then(|| name.to_string())
    };
    let mut changed = false;
    let mut edges: HashMap<String, Vec<String>> = HashMap::default();
    for (name, lines) in &mut blocks {
        // the terminator: the last instruction, or a switch over several lines
        let at = lines.iter().rposition(|line| {
            let line = line.trim_start();
            ["br ", "switch ", "ret ", "unreachable"].iter().any(|word| line.starts_with(word))
        })?;
        let text = lines[at].trim().to_string();
        let indent = leading_ws(&lines[at]).to_string();
        let targets: Vec<String> = if let Some(rest) = text.strip_prefix("br i1 ") {
            let mut parts = rest.split(',');
            let condition = parts.next()?;
            let (yes, no) = (label(parts.next()?)?, label(parts.next()?)?);
            match settled_int(condition, 1, &known) {
                Some(value) => {
                    let target = if value != 0 { yes } else { no };
                    lines[at] = format!("{indent}br label %{target}");
                    changed = true;
                    vec![target]
                }
                None => vec![yes, no],
            }
        } else if let Some(rest) = text.strip_prefix("br ") {
            vec![label(rest)?]
        } else if let Some(rest) = text.strip_prefix("switch ") {
            let end = lines[at..].iter().position(|line| line.contains(']'))? + at;
            let (selector, rest) = rest.split_once(',')?;
            let default = label(rest)?;
            let mut cases = Vec::new();
            let whole = lines[at..=end].join("\n");
            let inside = &whole[whole.find('[')? + 1..whole.rfind(']')?];
            for case in inside.lines().map(str::trim).filter(|case| !case.is_empty()) {
                // one case on a line, a plain number; anything else is not for this function
                if case.matches("label ").count() != 1 {
                    return None;
                }
                let (value, target) = case.split_once(',')?;
                let (width, value) = int_operands(value)?;
                cases.push((settled_int(value.first().filter(|value| !value.starts_with('%'))?, width, &known)?, label(target)?));
            }
            let (width, selector) = int_operands(selector)?;
            match settled_int(selector.first()?, width, &known) {
                Some(value) => {
                    let target = cases
                        .iter()
                        .find(|(case, _)| *case == value)
                        .map_or(default, |(_, target)| target.clone());
                    lines.splice(at..=end, [format!("{indent}br label %{target}")]);
                    changed = true;
                    vec![target]
                }
                None => std::iter::once(default).chain(cases.into_iter().map(|(_, target)| target)).collect(),
            }
        } else {
            Vec::new()
        };
        if !targets.iter().all(|target| names.contains(target)) {
            return None;
        }
        edges.insert(name.clone(), targets);
    }
    if !changed {
        return None;
    }
    let mut alive: HashSet<String> = HashSet::default();
    let mut pending = vec![blocks[0].0.clone()];
    while let Some(name) = pending.pop() {
        if alive.insert(name.clone()) {
            pending.extend(edges[&name].iter().cloned());
        }
    }
    let mut out = Vec::new();
    for (name, lines) in blocks.into_iter().filter(|(name, _)| alive.contains(name)) {
        for line in lines {
            if !is_phi_line(&line) {
                out.push(line);
                continue;
            }
            // incoming values of edges that are gone
            let (mut head, mut arms, mut rest) = (String::new(), Vec::new(), line.as_str());
            while let Some(open) = rest.find('[') {
                let close = open + rest[open..].find(']')?;
                let parts = split_top_level(&rest[open + 1..close], ',');
                if parts.len() == 2 && parts[1].trim().starts_with('%') {
                    if arms.is_empty() && head.is_empty() {
                        head = line[..line.len() - rest.len() + open].to_string();
                    }
                    let from = parts[1].trim()[1..].to_string();
                    if !names.contains(&from) {
                        return None;
                    }
                    arms.push((from, rest[open..=close].to_string()));
                } else if !arms.is_empty() {
                    return None;
                }
                rest = &rest[close + 1..];
            }
            // as many arms from a block as it has edges to here: a branch with twice the same target may have become one
            let mut left: HashMap<String, usize> = HashMap::default();
            arms.retain(|(from, _)| {
                let count = left.entry(from.clone()).or_insert_with(|| {
                    if alive.contains(from) { edges[from].iter().filter(|target| **target == name).count() } else { 0 }
                });
                let stays = *count > 0;
                *count = count.saturating_sub(1);
                stays
            });
            if arms.is_empty() {
                return None;
            }
            let arms = arms.into_iter().map(|(_, arm)| arm).collect::<Vec<_>>().join(", ");
            out.push(format!("{head}{arms}{rest}"));
        }
    }
    Some(out)
}

#[cfg(test)]
mod prune_tests {
    use super::*;

    #[test]
    fn settled_branches_lose_their_dead_side_and_its_functions() {
        let ll = r#"
@fc.MTL_FC_INIT_7_j = internal addrspace(2) externally_initialized constant i32 undef, section "air.fc_initializer", align 4
@kind = internal addrspace(2) global i32 undef

define internal void @_GLOBAL__sub_I_fc() section "air.static_init" {
  %1 = load i32, ptr addrspace(2) @fc.MTL_FC_INIT_7_j
  store i32 %1, ptr addrspace(2) @kind
  ret void
}

define internal i32 @dead(i32 %0) {
  ret i32 %0
}

define internal i32 @live(i32 %0) {
  ret i32 %0
}

define void @main(i32 %0, ptr addrspace(1) %1) {
  %3 = load i32, ptr addrspace(2) @kind, align 4
  %4 = icmp eq i32 %3, 0
  br i1 %4, label %5, label %7

5:                                                ; preds = %2
  %6 = call i32 @live(i32 %0)
  br label %9

7:                                                ; preds = %2
  %8 = call i32 @dead(i32 %0)
  br label %9

9:                                                ; preds = %7, %5
  %10 = phi i32 [ %6, %5 ], [ %8, %7 ]
  switch i32 %3, label %13 [
    i32 1, label %11
    i32 0, label %12
  ]

11:                                               ; preds = %9
  br label %13

12:                                               ; preds = %9
  store i32 %10, ptr addrspace(1) %1, align 4
  br label %13

13:                                               ; preds = %12, %11, %9
  ret void
}
"#;
        let out = prune_settled_branches(ll).expect("something is settled");
        assert!(!out.contains("@dead"), "{out}");
        assert!(out.contains("@live"), "{out}");
        assert!(out.contains("%10 = phi i32 [ %6, %5 ]\n"), "{out}");
        assert!(out.contains("br label %12"), "{out}");
        assert!(!out.contains("switch"), "{out}");
        assert!(!out.contains("\n11:") && !out.contains("\n7:"), "{out}");
        assert!(prune_settled_branches(&out).is_none(), "a second time changes nothing");
    }

    fn body(lines: &str) -> Vec<String> {
        lines.lines().map(str::to_string).collect()
    }

    fn pruned(lines: &str, kind: u32) -> Option<String> {
        let globals = crate::fxhash::map_from([("@kind".to_string(), crate::meta::StaticIntValue::Scalar(kind))]);
        prune_settled_body(&["%0".to_string()], &body(lines), &globals).map(|lines| lines.join("\n"))
    }

    #[test]
    fn two_edges_to_one_block_become_one_arm() {
        let out = pruned("  %2 = load i32, ptr addrspace(2) @kind\n  switch i32 %2, label %4 [\n    i32 1, label %3\n    i32 2, label %3\n  ]\n3:\n  %5 = phi i32 [ 7, %1 ], [ 7, %1 ]\n  br label %4\n4:\n  ret void", 2).unwrap();
        assert!(out.contains("phi i32 [ 7, %1 ]\n"), "{out}");
        assert!(out.contains("br label %3"), "{out}");
    }

    #[test]
    fn what_is_not_understood_stays() {
        let start = "  %2 = load i32, ptr addrspace(2) @kind\n";
        for rest in [
            "  switch i32 %2, label %4 [ i32 1, label %3 i32 2, label %4 ]\n3:\n  br label %4\n4:\n  ret void",
            "  switch i32 %2, label %4 [\n    i32 undef, label %3\n  ]\n3:\n  br label %4\n4:\n  ret void",
            "  %5 = icmp eq i32 %2, 1\n  br i1 %5, label %\"done now\", label %4\ndone:\n  br label %4\n4:\n  ret void",
            "  %5 = icmp eq i32 %2, 1\n  br i1 %5, label %9, label %4\n4:\n  ret void",
        ] {
            assert!(pruned(&format!("{start}{rest}"), 1).is_none(), "{rest}");
        }
        // negative and narrow numbers
        let out = pruned(&format!("{start}  %5 = trunc i32 %2 to i8\n  %6 = icmp eq i8 %5, -1\n  br i1 %6, label %3, label %4\n3:\n  br label %4\n4:\n  ret void"), 255).unwrap();
        assert!(out.contains("br label %3"), "{out}");
    }
}
