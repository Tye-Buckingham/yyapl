//! Instruction selection: turn converted TAC into RISC-V instructions.
const std = @import("std");
const c = @import("c");

const Emitter = @import("Emitter.zig");
const regs = @import("regs.zig");
const util = @import("util.zig");

const HS = regs.HS;
const c_str_cmp = util.c_str_cmp;

fn trim(s: []const u8) []const u8 {
    return std.mem.trim(u8, s, " \t\n\r");
}

fn parse_bis(operand: []const u8) ?struct {
    o: []const u8,
    b: []const u8,
    i: []const u8,
    s: []const u8,
} {
    var o: []const u8 = "0";

    const lparen = std.mem.indexOfScalar(u8, operand, '(') orelse return null;

    if (operand[operand.len - 1] != ')') return null;

    if (lparen > 0) {
        o = trim(operand[0..lparen]);
    }

    const inner = operand[lparen + 1 .. operand.len - 1];

    var it = std.mem.splitScalar(u8, inner, ',');

    const b = trim(it.next() orelse return null);
    const i = trim(it.next() orelse return null);
    const s = trim(it.next() orelse return null);

    if (it.next() != null) return null;

    return .{
        .o = o,
        .b = b,
        .i = i,
        .s = s,
    };
}

fn insert_bis_expansion(
    allocator: std.mem.Allocator,
    t: *c.struct_tac,
    w: *std.Io.Writer,
) !void {
    if (parse_bis(std.mem.span(t.r))) |bis| {
        const scale = try std.fmt.parseInt(usize, bis.s, 10);
        const scratch = try regs.get_matching_scratch(allocator, std.mem.span(t.r), HS.R);
        defer allocator.free(scratch);
        try w.print(
            "\tslli {s}, {s}, {d}\n",
            .{ scratch, bis.i, std.math.log2(scale) },
        );
        try w.print(
            "\tadd {s}, {s}, {s}\n",
            .{ scratch, bis.b, scratch },
        );

        const temp = try std.fmt.allocPrint(allocator, "{s}({s})", .{ bis.o, scratch });
        std.c.free(t.r);
        t.r = try allocator.dupeSentinel(u8, temp, 0);
        allocator.free(temp);
    }

    if (parse_bis(std.mem.span(t.l))) |bis| {
        const scale = try std.fmt.parseInt(usize, bis.s, 10);
        const scratch = try regs.get_matching_scratch(allocator, std.mem.span(t.l), HS.L);
        defer allocator.free(scratch);
        try w.print(
            "\tslli {s}, {s}, {d}\n",
            .{ scratch, bis.i, std.math.log2(scale) },
        );
        try w.print(
            "\tadd {s}, {s}, {s}\n",
            .{ scratch, bis.b, scratch },
        );

        const temp = try std.fmt.allocPrint(allocator, "{s}({s})", .{ bis.o, scratch });
        std.c.free(t.l);
        t.l = try allocator.dupeSentinel(u8, temp, 0);
        allocator.free(temp);
    }
}

fn emit_assignment(tac: *c.struct_tac, w: *std.Io.Writer) !void {
    const is_l_reg = regs.is_reg(std.mem.span(tac.l));
    const is_r_reg = regs.is_reg(std.mem.span(tac.r));

    const is_r_imm = std.fmt.parseInt(isize, std.mem.span(tac.r), 10) catch null != null;

    var is_l_mem = !is_l_reg;
    var is_r_mem = !is_r_reg and !is_r_imm;

    if (std.mem.indexOf(u8, std.mem.span(tac.l), "(")) |_| {
        is_l_mem = false;
    }

    if (std.mem.indexOf(u8, std.mem.span(tac.r), "(")) |_| {
        is_r_mem = false;
    }
    const allocator = std.heap.c_allocator;
    // reg, imm
    if (is_r_imm) {
        w.print("\tli {s}, {s}\n", .{
            std.mem.span(tac.l),
            std.mem.span(tac.r),
        }) catch return;
        // reg, reg
    } else if (is_l_reg and is_r_reg) {
        var mv: []const u8 = "mv"; // x->x
        if (tac.l[0] == 'f' and tac.r[0] == 'x') {
            mv = "fcvt.d.l";
        } else if (tac.l[0] == 'x' and tac.r[0] == 'f') {
            mv = "fcvt.l.d";
        } else if (tac.l[0] == 'f' and tac.r[0] == 'f') {
            mv = "fmv.d";
        }
        w.print("\t{s} {s}, {s}\n", .{
            mv,
            std.mem.span(tac.l),
            std.mem.span(tac.r),
        }) catch return;
        // reg, offset()
    } else if (is_l_reg and !is_r_mem) {
        var ld: []const u8 = "ld";
        if (tac.l[0] == 'f') {
            ld = "fld";
        }
        w.print("\t{s} {s}, {s}\n", .{
            ld, std.mem.span(tac.l), std.mem.span(tac.r),
        }) catch return;
        // reg, mem
    } else if (is_l_reg and is_r_mem) {
        const scratch = try regs.get_matching_scratch(allocator, std.mem.span(tac.r), HS.R);
        defer allocator.free(scratch);
        w.print("\t{s} {s}, {s}\n", .{ "la", scratch, std.mem.span(tac.r) }) catch return;
        var ld: []const u8 = "ld";
        if (tac.l[0] == 'f') {
            ld = "fld";
        }
        w.print("\t{s} {s}, 0({s})\n", .{
            ld, std.mem.span(tac.l), scratch,
        }) catch return;
        // mem, reg
    } else if (is_l_mem and is_r_reg) {
        const scratch = try regs.get_matching_scratch(allocator, std.mem.span(tac.r), HS.R);
        defer allocator.free(scratch);
        w.print("\t{s} {s}, {s}\n", .{ "la", scratch, std.mem.span(tac.l) }) catch return;
        if (tac.r[0] == 'f') {
            w.print("\t{s} {s}, 0({s})\n", .{ "fsd", std.mem.span(tac.r), scratch }) catch return;
        } else {
            w.print("\t{s} {s}, 0({s})\n", .{
                "sd", std.mem.span(tac.r), scratch,
            }) catch return;
        }
        // offset(), reg
    } else if (!is_l_mem and is_r_reg) {
        if (tac.r[0] == 'f') {
            w.print("\t{s} {s}, {s}\n", .{ "fsd", std.mem.span(tac.r), std.mem.span(tac.l) }) catch return;
        } else {
            w.print("\t{s} {s}, {s}\n", .{
                "sd", std.mem.span(tac.r), std.mem.span(tac.l),
            }) catch return;
        }
    } else {
        std.debug.print("Unknown '=' type.\n{s} {s} {s}\n", .{ std.mem.span(tac.op), std.mem.span(tac.l), std.mem.span(tac.r) });
    }
}

// for instructions without an immediate form
fn emit_reg_op(op: []const u8, tac: *c.struct_tac, w: *std.Io.Writer) !void {
    const l = std.mem.span(tac.l);
    var r: []const u8 = std.mem.span(tac.r);
    if (regs.is_imm(r)) {
        try w.print("\tli x6, {s}\n", .{r});
        r = "x6";
    }
    try w.print("\t{s} {s}, {s}, {s}\n", .{ op, l, l, r });
}

pub fn emit_tacs(self: *Emitter, t: ?*c.struct_tac, ts: ?*c.struct_tac_stack, w: *std.Io.Writer) !void {
    const allocator = std.heap.c_allocator;
    if (t) |tac| {
        // w.print("# {s} {s}, {s}\n", .{ std.mem.span(tac.op), std.mem.span(tac.l), std.mem.span(tac.r) }) catch return;
        insert_bis_expansion(std.heap.c_allocator, tac, w) catch {};
        if (c_str_cmp(tac.op, "!=") or c_str_cmp(tac.op, "==")) {
            // no newline, wait for following label
            if (tac.next) |label| {
                if (c_str_cmp(label.*.op, "je")) {
                    w.print("\t{s} {s}, {s}, {s}\n", .{ "beq", std.mem.span(tac.l), std.mem.span(tac.r), std.mem.span(label.*.l) }) catch return;
                } else {
                    w.print("\t{s} {s}, {s}, {s}\n", .{ "bne", std.mem.span(tac.l), std.mem.span(tac.r), std.mem.span(label.*.l) }) catch return;
                }
            } else {
                std.debug.print("No label following comparison\n", .{});
            }
        } else if (c_str_cmp(tac.op, "=")) {
            try emit_assignment(tac, w);
        } else if (c_str_cmp(tac.op, "=&")) {
            if (!regs.is_reg(std.mem.span(tac.l))) {
                const scratch = try regs.get_matching_scratch(allocator, std.mem.span(tac.r), HS.R);
                defer allocator.free(scratch);
                w.print("\t{s} {s}, {s}\n", .{ "la", scratch, std.mem.span(tac.r) }) catch return;
                w.print("\t{s} {s}, {s}\n", .{ "sd", scratch, std.mem.span(tac.l) }) catch return;
            } else if (std.mem.indexOf(u8, std.mem.span(tac.r), "(sp)")) |idx| {
                // addi x6, sp, _start_a
                const stack_name = std.mem.span(tac.r)[0..idx];
                w.print("\t{s} {s}, {s}, {s}\n", .{ "addi", std.mem.span(tac.l), "sp", stack_name }) catch return;
            } else {
                w.print("\t{s} {s}, {s}\n", .{ "la", std.mem.span(tac.l), std.mem.span(tac.r) }) catch return;
            }
        } else if (c_str_cmp(tac.op, "r2i")) {
            w.print("\t{s} {s}, {s}, {s}\n", .{ "fcvt.l.d", std.mem.span(tac.l), std.mem.span(tac.r), "rtz" }) catch return;
        } else if (c_str_cmp(tac.op, "cdf")) {
            // no direction flow unlike x86-64
        } else if (c_str_cmp(tac.op, "rep")) {
            // needs a full loop, no rep instruction
            // TODO: TAC is too x86 specific
        } else if (c_str_cmp(tac.op, "push")) {
            // TODO: above
        } else if (c_str_cmp(tac.op, "L")) {
            w.print("\n{s}\n", .{std.mem.span(tac.l)}) catch return;
        } else if (c_str_cmp(tac.op, "jmp")) {
            w.print("\t{s} {s}\n", .{ "j", std.mem.span(tac.l) }) catch return;
        } else if (c_str_cmp(tac.op, "+")) {
            if (regs.is_imm(std.mem.span(tac.r))) {
                w.print("\t{s} {s}, {s}, {s}\n", .{ "addi", std.mem.span(tac.l), std.mem.span(tac.l), std.mem.span(tac.r) }) catch return;
            } else {
                w.print("\t{s} {s}, {s}, {s}\n", .{ "add", std.mem.span(tac.l), std.mem.span(tac.l), std.mem.span(tac.r) }) catch return;
            }
        } else if (c_str_cmp(tac.op, "-")) {
            try emit_reg_op("sub", tac, w);
        } else if (c_str_cmp(tac.op, "*")) {
            try emit_reg_op("mul", tac, w);
        } else if (c_str_cmp(tac.op, "/")) {
            try emit_reg_op("div", tac, w);
        } else if (c_str_cmp(tac.op, "call")) {
            if (c_str_cmp(tac.l, "__exit__")) {
                _ = w.write("\tli a7, 93\n") catch return;
                _ = w.write("\tecall\n") catch return;
            } else if (!c_str_cmp(tac.l, "__real2int__")) {
                w.print("\t{s} {s}\n", .{ "jal", std.mem.span(tac.l) }) catch return;
            }
        } else if (c_str_cmp(tac.op, "calli")) {
            const scratch = try regs.get_matching_scratch(allocator, std.mem.span(tac.r), HS.R);
            defer allocator.free(scratch);
            if (!regs.is_reg(std.mem.span(tac.l))) {
                w.print("\t{s} {s}, {s}\n", .{ "ld", scratch, std.mem.span(tac.l) }) catch return;
                w.print("\t{s} ra, {s}, 0\n", .{ "jalr", scratch }) catch return;
            } else {
                w.print("\t{s} ra, {s}, 0\n", .{ "jalr", std.mem.span(tac.l) }) catch return;
            }
        } else if (c_str_cmp(tac.op, "<<")) {
            if (regs.is_reg(std.mem.span(tac.r))) {
                w.print("\t{s} {s}, {s}, {s}\n", .{ "sllw", std.mem.span(tac.l), std.mem.span(tac.l), std.mem.span(tac.r) }) catch return;
            } else {
                w.print("\t{s} {s}, {s}, {s}\n", .{ "slliw", std.mem.span(tac.l), std.mem.span(tac.l), std.mem.span(tac.r) }) catch return;
            }
        } else if (c_str_cmp(tac.op, ">>")) {
            if (regs.is_reg(std.mem.span(tac.r))) {
                w.print("\t{s} {s}, {s}, {s}\n", .{ "srlw", std.mem.span(tac.l), std.mem.span(tac.l), std.mem.span(tac.r) }) catch return;
            } else {
                w.print("\t{s} {s}, {s}, {s}\n", .{ "srliw", std.mem.span(tac.l), std.mem.span(tac.l), std.mem.span(tac.r) }) catch return;
            }
        } else if (c_str_cmp(tac.op, "dbg")) {
            w.print("\t.loc 1 {s}\n", .{std.mem.span(tac.r)}) catch return;
        }

        w.flush() catch {
            std.debug.print("Stack section flush failed \n", .{});
        };
        try emit_tacs(self, tac.next, ts, w);
    }
}
