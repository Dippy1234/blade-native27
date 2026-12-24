
// SPDX-License-Identifier: LGPL-3.0-or-later (a change to NullMoth's fork of metal2vulkan, by Blade Native)
/// A list of buffers (`array_ref<void>`) that a kernel reads itself, with a number known only while it runs. The list is the address table from the first
/// buffer's place on, not that buffer's contents: those were taken for addresses, and the chip stopped with a memory fault (Apple's 4-bit weights).
/// Only whole 32-bit words of the list that are loaded are understood; anything else is refused.
pub(in crate::passes) fn read_buffer_lists_from_the_table(ctx: &mut Ctx) -> Result<(), String> {
    let mut lists = Vec::new();
    for (binding, location) in std::mem::take(&mut ctx.buffer_lists) {
        // every variable at the binding: later steps make a second view of a buffer
        let of = |wanted: Decoration, value: u32| {
            ctx.module.annotations.iter().filter(move |i| {
                i.class.opcode == Op::Decorate
                    && i.operands.get(1) == Some(&Operand::Decoration(wanted))
                    && i.operands.get(2) == Some(&Operand::LiteralBit32(value))
            })
        };
        let in_set = of(Decoration::DescriptorSet, ctx.descriptor_layout.set)
            .map(|i| i.operands[0].clone())
            .collect::<Vec<_>>();
        for inst in of(Decoration::Binding, binding).filter(|i| in_set.contains(&i.operands[0])) {
            if let Operand::IdRef(var) = inst.operands[0] {
                lists.push((var, location));
            }
        }
    }
    for (var, location) in lists {
        let refuse = |what: &str| Err(format!("list of buffers at {location}: {what}"));
        let mut chains = HashSet::default();
        for inst in ctx.module.functions.iter().flat_map(|f| f.all_inst_iter()) {
            if !inst.operands.contains(&Operand::IdRef(var)) {
                continue;
            }
            if !matches!(inst.class.opcode, Op::AccessChain | Op::InBoundsAccessChain)
                || inst.operands.len() != 3
                || inst.operands[0] != Operand::IdRef(var)
            {
                return refuse("used in a way that is not known");
            }
            chains.extend(inst.result_id);
        }
        if chains.is_empty() {
            continue;
        }
        for inst in ctx.module.functions.iter().flat_map(|f| f.all_inst_iter()) {
            let uses = inst.operands.iter().any(|o| matches!(o, Operand::IdRef(id) if chains.contains(id)));
            if uses && inst.class.opcode != Op::Load {
                return refuse("an entry is not only loaded");
            }
        }
        let uint = ctx.ty_uint();
        let word_ptr = ctx.ty_ptr(StorageClass::StorageBuffer, uint);
        let types: HashMap<Word, Word> = ctx
            .module
            .all_inst_iter()
            .chain(ctx.new_globals.iter())
            .filter_map(|i| Some((i.result_id?, i.result_type?)))
            .collect();
        let zero = ctx.const_uint(0);
        let one = ctx.const_uint(1);
        let first = ctx.const_uint(location);
        for inst in ctx.module.functions.iter().flat_map(|f| f.all_inst_iter()) {
            if !inst.result_id.is_some_and(|id| chains.contains(&id)) {
                continue;
            }
            let [_, Operand::IdRef(member), Operand::IdRef(index)] = inst.operands.as_slice() else {
                return refuse("an index is not a value");
            };
            if inst.result_type != Some(word_ptr) || *member != zero || types.get(index) != Some(&uint) && *index != zero && *index != one {
                return refuse("read in pieces other than 32-bit words");
            }
        }
        let (table, table_ptr, None) = ensure_address_table(ctx)? else {
            return refuse("the address table has another form");
        };
        for f in 0..ctx.module.functions.len() {
            for b in 0..ctx.module.functions[f].blocks.len() {
                let old = std::mem::take(&mut ctx.module.functions[f].blocks[b].instructions);
                let mut new = Vec::with_capacity(old.len());
                for inst in old {
                    if !inst.result_id.is_some_and(|id| chains.contains(&id)) {
                        new.push(inst);
                        continue;
                    }
                    let index = inst.operands[2].clone();
                    let mut value = |op, a: Operand, b: Word| {
                        let id = ctx.module.fresh_id();
                        new.push(Instruction::new(op, Some(uint), Some(id), vec![a, Operand::IdRef(b)]));
                        id
                    };
                    let entry = value(Op::ShiftRightLogical, index.clone(), one);
                    let place = value(Op::IAdd, Operand::IdRef(entry), first);
                    let half = value(Op::BitwiseAnd, index, one);
                    new.push(Instruction::new(
                        Op::AccessChain,
                        Some(table_ptr),
                        inst.result_id,
                        [table, zero, place, half].map(Operand::IdRef).to_vec(),
                    ));
                }
                ctx.module.functions[f].blocks[b].instructions = new;
            }
        }
    }
    Ok(())
}
