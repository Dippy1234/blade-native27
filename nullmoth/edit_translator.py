# SPDX-License-Identifier: GPL-3.0-only
"""The changes to a private copy of NullMoth's translator (LGPL 3 or later, from metal2vulkan by Anees Iqbal). usage: edit_translator.py <translator folder>"""
import sys
from pathlib import Path
SRC = Path(sys.argv[1]) / 'translator/src'
def edit(name, old, new):
    p = SRC / name; s = p.read_text()
    if new in s: return
    if s.count(old) != 1: raise SystemExit(f'{name}: another version of NullMoth')
    p.write_text(s.replace(old, new))
# [[object, max_total_threadgroups_per_mesh_grid(n)]]: the shader's own promise not to ask for more; nothing to translate
old = '                Some(node) if node.trim().is_empty() => return None,\n'
edit('meta/mod.rs', old, old + '                Some(node) if node.contains("!\\"air.max_mesh_work_groups\\"") => return None,\n')
# What a mesh function writes itself goes to its own block. The handle was looked for with "nocapture" or nothing before it; the compiler of macOS 27 writes
# "captures(none)", nothing was found, and the vertices went over the arguments of the draw: -1.0 taken for a count of 3 billion.
edit('mesh_lower.rs', '''                for form in [
                    format!("{out_ty} {mesh_value}"),
                    format!("{out_ty} nocapture {mesh_value}"),
                ] {
                    for end in [",", ")"] {
                        l = l.replace(&format!("{form}{end}"), &format!("{out_ty} %m2v.mesh{end}"));
                    }
                }
''', '''                l = replace_value(&l, &mesh_value, "%m2v.mesh");
''')
edit('mesh_lower.rs', '''#[cfg(test)]
mod mesh_lower_tests {
    use super::*;
''', '''/// `old`, a whole LLVM value name, becomes `new` whatever attributes stand before it.
fn replace_value(line: &str, old: &str, new: &str) -> String {
    if old.is_empty() {
        return line.to_string();
    }
    let part_of_a_name = |c: char| c.is_ascii_alphanumeric() || "._$-".contains(c);
    let (mut out, mut rest) = (String::with_capacity(line.len()), line);
    while let Some(at) = rest.find(old) {
        let after = &rest[at + old.len()..];
        out.push_str(&rest[..at]);
        out.push_str(if after.starts_with(part_of_a_name) { old } else { new });
        rest = after;
    }
    out + rest
}

#[cfg(test)]
mod mesh_lower_tests {
    use super::*;

    #[test]
    fn a_handle_is_found_whatever_attribute_stands_before_it() {
        for a in ["", "nocapture ", "captures(none) "] {
            let l = format!("call void @f(ptr addrspace(1) {a}%0, i32 %01, ptr %0.x)");
            let want = format!("call void @f(ptr addrspace(1) {a}%m2v.mesh, i32 %01, ptr %0.x)");
            assert_eq!(replace_value(&l, "%0", "%m2v.mesh"), want);
        }
    }
''')
# A replacement list was written out as text again for every block of a function: blocks times replacements, more than ten minutes for one shader of Geekbench 7. Once is enough.
S = 'native/tir/substitute.rs'
edit(S, '''    fn substitute_values_impl(&mut self, substitutions: &Substitutions, include_phis: bool) {
        if substitutions.is_empty() {
            return;
        }
        let tokens = token_map(substitutions);
''', '''    fn substitute_values_impl(
        &mut self,
        substitutions: &Substitutions,
        tokens: &HashMap<String, String>,
        include_phis: bool,
    ) {
        if substitutions.is_empty() {
            return;
        }
''')
edit(S, '                substitute_inst(inst, substitutions, &tokens);\n', '                substitute_inst(inst, substitutions, tokens);\n')
edit(S, '''        self.substitute_values_impl(substitutions, true);
    }
''', '''        self.substitute_values_impl(substitutions, &token_map(substitutions), true);
    }

    /// `substitute_values` for many blocks and one list.
    pub(in crate::native) fn substitute_values_in<'a>(
        blocks: impl Iterator<Item = &'a mut TirBlock>,
        substitutions: &Substitutions,
    ) {
        let tokens = token_map(substitutions);
        for block in blocks {
            block.substitute_values_impl(substitutions, &tokens, true);
        }
    }
''')
edit(S, '        self.substitute_values_impl(substitutions, false);\n', '        self.substitute_values_impl(substitutions, &token_map(substitutions), false);\n')
edit('native/ir/static_init.rs', '''                        .is_none_or(|result| !substitutions.contains_key(result))
                });
                typed.substitute_values(&substitutions);
            }
''', '''                        .is_none_or(|result| !substitutions.contains_key(result))
                });
            }
            crate::native::tir::TirBlock::substitute_values_in(
                function.blocks.iter_mut().filter_map(|block| block.typed_mut()),
                &substitutions,
            );
''')
# A phi that only repeats a phi that goes in the same round was sent to the one that goes: "unknown SSA value"
edit('native/inline.rs', '''        if map.is_empty() {
            break;
        }
        let empty = HashMap::default();
        let body = std::mem::take(&mut f.body);
''', '''        if map.is_empty() {
            break;
        }
        let ends: HashMap<String, String> = map
            .iter()
            .map(|(name, first)| {
                let (mut end, mut steps) = (first, 0);
                while let Some(next) = map.get(end).filter(|_| steps <= map.len()) {
                    (end, steps) = (next, steps + 1);
                }
                (name.clone(), end.clone())
            })
            .collect();
        if ends.iter().any(|(_, end)| ends.contains_key(end)) {
            break; // phis that only repeat one another: left as they are
        }
        let map = ends;
        let empty = HashMap::default();
        let body = std::mem::take(&mut f.body);
''')
# A very large module is thinned before its helpers are copied into one another (prune.rs). Smaller ones keep the way that is known to work.
rust = (Path(__file__).resolve().parent / 'prune.rs').read_text()
edit('native/inline.rs', '''    let inlined = try_inline(san_ll, None).unwrap_or_else(|| san_ll.to_string());
    let mut items = parse_items(&inlined)?;
''', '''    let pruned = (san_ll.len() > 2 << 20).then(|| prune_settled_branches(san_ll)).flatten();
    let thin = pruned.as_deref().unwrap_or(san_ll);
    let inlined = try_inline(thin, None).unwrap_or_else(|| thin.to_string());
    let mut items = parse_items(&inlined)?;
''')
p = SRC / 'native/inline.rs'; s = p.read_text(); mark = '\n// SPDX-License-Identifier: LGPL-3.0-or-later (a change'; s = s.split('\n/// Before the helpers of a very large module')[0]
p.write_text(s.split(mark)[0] + rust)
# A list of buffers that a kernel reads itself comes from the address table (lists.rs)
edit('passes/mod.rs', '    bound_buffer_vars: HashSet<Word>,\n', '    bound_buffer_vars: HashSet<Word>,\n    /// lists of buffers (`array_ref<void>`): the descriptor binding, and the first buffer\'s place in the address table\n    buffer_lists: Vec<(Word, u32)>,\n')
edit('passes/mod.rs', '            bound_buffer_vars: HashSet::default(),\n', '            bound_buffer_vars: HashSet::default(),\n            buffer_lists: Vec::new(),\n')
edit('passes/mod.rs', '    let bound_buffer_vars = ctx.bound_buffer_vars.clone();\n    resources::retire', '    resources::read_buffer_lists_from_the_table(&mut ctx)?;\n    let bound_buffer_vars = ctx.bound_buffer_vars.clone();\n    resources::retire')
edit('passes/stage_input/mod.rs', '''            bindings.push((*pid, ParamBinding::Buffer { var, wrap }));
            buffer_structs.push((var, struct_ty));
''', '''            if matches!(stage, Stage::Kernel)
                && kern.and_then(|m| m.buffer_type_name(idx)).is_some_and(crate::meta::is_device_buffer_array_type_name)
            {
                if let Some(KernRole::Buffer(place)) = kern.and_then(|m| m.role_of(idx)) {
                    ctx.buffer_lists.push((binding, *place));
                }
            }
            bindings.push((*pid, ParamBinding::Buffer { var, wrap }));
            buffer_structs.push((var, struct_ty));
''')
p = SRC / 'passes/resources/buffer_addresses.rs'; s = p.read_text()
p.write_text(s.split('\n// SPDX-License-Identifier: LGPL-3.0-or-later (a change')[0] + (Path(__file__).resolve().parent / 'lists.rs').read_text())
