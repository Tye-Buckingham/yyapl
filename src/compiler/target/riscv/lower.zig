//! Fix up converted TAC so it is valid RISC-V: give spills stack slots
//! and add scratch moves where an operand must be in a register.
const std = @import("std");
const c = @import("c");

const Emitter = @import("Emitter.zig");
const regs = @import("regs.zig");
const util = @import("util.zig");

const HS = regs.HS;
const c_str_cmp = util.c_str_cmp;

fn needs_accumulator(op: []const u8) bool {
    const accum_ops = [_][]const u8{ "+", "-", "/", "*", "<<", ">>" };
    for (accum_ops) |ao| {
        if (std.mem.eql(u8, op, ao)) {
            return true;
        }
    }
    return false;
}

fn needs_scratch(t: *c.struct_tac) ?HS {
    const not_required = [_][]const u8{
        "=&",
        "call",
        "calli",
        "je",
        "jne",
        "jmp",
        "[jne]",
        "[je]",
        "[==]",
        "[!=]",
        "L",
        "dbg",
        "label",
    };
    for (not_required) |nr| {
        if (c_str_cmp(t.op, nr)) {
            return null;
        }
    }
    const lhs_is_reg = regs.is_reg(std.mem.span(t.l));
    const rhs_is_reg = regs.is_reg(std.mem.span(t.r));
    const rhs_is_imm = regs.is_imm(std.mem.span(t.r));

    if (lhs_is_reg) {
        if (rhs_is_reg) {
            return null;
        }
        if (rhs_is_imm) {
            return null;
        }
    }

    const needs_bhs = [_][]const u8{ "+", "-", "/", "*", "==", "!=" };
    for (needs_bhs) |bhs| {
        if (c_str_cmp(t.op, bhs)) {
            if (!rhs_is_reg) {
                return HS.R;
            }
            if (!lhs_is_reg) {
                return HS.L;
            }
        }
    }

    if (rhs_is_imm and !lhs_is_reg) {
        return HS.L;
    }

    return null;
}

fn get_post_scratch_save(allocator: std.mem.Allocator, orig_lhs: []const u8, scratch_lhs: []const u8) !*c.struct_tac {
    const mv: *c.struct_tac = c.Tac();

    mv.op = try allocator.dupeSentinel(u8, "=", 0);
    mv.l = try allocator.dupeSentinel(u8, orig_lhs, 0);
    mv.r = try allocator.dupeSentinel(u8, scratch_lhs, 0);

    return mv;
}

fn get_scratch_move(allocator: std.mem.Allocator, t: *c.struct_tac, side: HS) !*c.struct_tac {
    const mv: *c.struct_tac = c.Tac();
    const scr_reg = try regs.get_matching_scratch(allocator, std.mem.span(t.r), side);
    defer allocator.free(scr_reg);
    mv.op = try allocator.dupeSentinel(u8, "=", 0);
    mv.l = try allocator.dupeSentinel(u8, scr_reg, 0);

    switch (side) {
        HS.R => {
            mv.r = try allocator.dupeSentinel(u8, std.mem.span(t.r), 0);
            std.c.free(t.r);
            t.r = try allocator.dupeSentinel(u8, std.mem.span(mv.l), 0);
        },
        HS.L => {
            mv.r = try allocator.dupeSentinel(u8, std.mem.span(t.l), 0);
            std.c.free(t.l);
            t.l = try allocator.dupeSentinel(u8, std.mem.span(mv.l), 0);
        },
        else => {
            return error.InvalidArgument;
        },
    }

    return mv;
}

pub fn backpatch(self: *Emitter, tf: ?*c.struct_tac_func, global: ?*c.struct_tac_func) !void {
    if (tf) |tac_func| {
        const allocator = std.heap.c_allocator;
        var curr: ?*c.struct_tac = tac_func.stms;
        var prev: ?*c.struct_tac = null;
        try self.convert_regs(&curr, tac_func, global);
        curr = tac_func.stms;

        while (curr) |current| {

            // handles spills
            if (std.mem.indexOf(u8, std.mem.span(current.l), "%spill")) |_| {
                const spill: *c.struct_spill = try allocator.create(c.struct_spill);
                spill.spill = try allocator.dupeSentinel(u8, std.mem.span(current.l)[1..], 0);
                spill.pos = -1;
                spill.next = null;
                c.stack_add_spill(tf, spill, "(sp)", c.SPILL_TEMP);
                std.c.free(current.l);
                current.l = try allocator.dupeSentinel(u8, std.mem.span(spill.spill), 0);
                c.spill_free(spill);
            }

            if (std.mem.indexOf(u8, std.mem.span(current.r), "%spill")) |_| {
                const spill: *c.struct_spill = try allocator.create(c.struct_spill);
                spill.spill = try allocator.dupeSentinel(u8, std.mem.span(current.r)[1..], 0);
                spill.pos = -1;
                spill.next = null;
                c.stack_add_spill(tf, spill, "(sp)", c.SPILL_TEMP);
                std.c.free(current.r);
                current.r = try allocator.dupeSentinel(u8, std.mem.span(spill.spill), 0);
                c.spill_free(spill);
            }
            var mvs: u8 = 0;
            const current_lhs: []const u8 = try allocator.dupe(u8, std.mem.span(current.l));
            defer allocator.free(current_lhs);
            while (needs_scratch(current)) |hs| {
                const mv = try get_scratch_move(allocator, current, hs);

                if (prev) |p| {
                    p.next = mv;
                }
                mv.next = curr;

                prev = mv;
                mvs += 1;
            }
            // if both ops are mem then store back last lhs reg
            if (mvs == 2 and needs_accumulator(std.mem.span(current.op))) {
                const mv = try get_post_scratch_save(allocator, current_lhs, std.mem.span(current.l));
                // insert after current
                if (current.next) |next| {
                    mv.next = next;
                    current.next = mv;
                    // or make new current
                } else {
                    current.next = mv;
                }

                // move forward an extra as 'next' already handled
                prev = curr;
                curr = mv;
            }

            prev = curr;
            curr = if (current.next) |next| next else null;
        }
        try backpatch(self, tac_func.next, global);
    }
}
