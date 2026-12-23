//! Convert TAC operands (pseudo registers, stack and static variables,
//! literals) into RISC-V operands.
const std = @import("std");
const c = @import("c");

const Emitter = @import("Emitter.zig");
const regs = @import("regs.zig");
const util = @import("util.zig");

const RegKind = regs.RegKind;
const c_str_cmp = util.c_str_cmp;

fn get_mem_offset(allocator: std.mem.Allocator, input: []const u8) !struct { offset: isize, out_str: []const u8 } {
    if (input.len == 0) {
        return .{ .offset = 0, .out_str = try allocator.dupe(u8, "") };
    }

    const plus_idx = std.mem.indexOf(u8, input, "+") orelse {
        return .{
            .offset = 0,
            .out_str = try allocator.dupe(u8, input),
        };
    };

    const reg_part = input[0..plus_idx];

    var mult: isize = 0;
    if (std.mem.indexOf(u8, input[plus_idx..], "byte")) |_| {
        mult = 8; // TODO
    } else if (std.mem.indexOf(u8, input[plus_idx..], "int")) |_| {
        mult = 8;
    } else {
        mult = 16;
    }

    var i = plus_idx + 1;
    if (i >= input.len) {
        return .{
            .offset = -1,
            .out_str = try allocator.dupe(u8, reg_part),
        };
    }

    if (!std.ascii.isDigit(input[i])) {
        return .{
            .offset = -2,
            .out_str = try allocator.dupe(u8, reg_part),
        };
    }

    while (i < input.len and !std.ascii.isDigit(input[i])) : (i += 1) {}

    if (i >= input.len) {
        return .{
            .offset = 0,
            .out_str = try allocator.dupe(u8, reg_part),
        };
    }

    const num = util.atoi(input[i..]);

    return .{
        .offset = num * mult,
        .out_str = try allocator.dupe(u8, reg_part),
    };
}

fn get_mem_reg_offset(allocator: std.mem.Allocator, input: []const u8) !struct { offset: usize, out_str: []const u8 } {
    if (input.len == 0) {
        return .{ .offset = 0, .out_str = try allocator.dupe(u8, "") };
    }
    const plus = std.mem.indexOf(u8, input, "+") orelse return .{ .offset = 0, .out_str = try allocator.dupe(u8, "") };
    const offset: []const u8 = input[plus..];
    var mult: u8 = 0;
    if (std.mem.indexOf(u8, offset, "byte")) |_| {
        mult = 8; // TODO
    } else if (std.mem.indexOf(u8, offset, "int")) |_| {
        mult = 8;
    } else if (std.mem.indexOf(u8, offset, "real")) |_| {
        mult = 16;
    } else {
        return .{ .offset = 0, .out_str = try allocator.dupe(u8, "") };
    }

    return .{ .offset = mult, .out_str = try allocator.dupe(u8, offset[1..]) };
}

fn is_on_stack(name: []const u8, tf: ?*c.struct_tac_func) !bool {
    const tac_func: *c.struct_tac_func = tf orelse return error.NullPointer;
    const tac_stack: *c.struct_tac_stack = tac_func.stack;
    var t: ?*c.struct_tac = tac_stack.declares;
    while (t) |tac| {
        if (c_str_cmp(tac.l, name)) {
            return true;
        }
        t = if (tac.next) |next| next else null;
    }
    return false;
}

fn convert_reg(self: *Emitter, c_alloc: std.mem.Allocator, reg: []const u8, tf: ?*c.struct_tac_func) ![]const u8 {
    var ret: ?[]const u8 = null;

    if (std.mem.eql(u8, reg, "(null)")) {
        return c_alloc.dupe(u8, reg);
    }

    const tac_func = tf orelse return error.NullPointer;

    const r_offset = try get_mem_reg_offset(c_alloc, reg);
    const mult: usize = r_offset.offset;
    var reg_offset: []const u8 = r_offset.out_str;
    if (!std.mem.eql(u8, reg_offset, "")) {
        const temp = try c_alloc.dupe(u8, reg_offset);
        c_alloc.free(reg_offset);
        reg_offset = try convert_reg(self, c_alloc, temp, tac_func);
        c_alloc.free(temp);
    }
    defer c_alloc.free(reg_offset);

    const m_offset = try get_mem_offset(c_alloc, reg);
    const mem_offset = m_offset.offset;
    var cmp = m_offset.out_str;
    defer c_alloc.free(m_offset.out_str);

    var rk: RegKind = RegKind.NOT_REG;
    if (std.mem.indexOf(u8, cmp, "int_")) |idx| {
        cmp = cmp[idx..];
        rk = RegKind.REG_INT;
    } else if (std.mem.indexOf(u8, cmp, "byte_")) |idx| {
        cmp = cmp[idx..];
        rk = RegKind.REG_BYTE;
    } else if (std.mem.indexOf(u8, cmp, "real_")) |idx| {
        cmp = cmp[idx..];
        rk = RegKind.REG_REAL;
    } else if (std.mem.indexOf(u8, cmp, "fn_")) |idx| {
        cmp = cmp[idx..];
        rk = RegKind.REG_INT;
    }

    var ret_reg: [16]u8 = undefined;
    var exit_reg: [16]u8 = undefined;
    const ret_slice = try std.fmt.bufPrint(&ret_reg, "%tr{d}", .{c.get_ret_reg()});
    const exit_slice = try std.fmt.bufPrint(&exit_reg, "%tr{d}", .{c.get_exit_reg()});

    if (cmp.len == 0) {
        ret = try c_alloc.dupe(u8, reg);
    } else if (std.mem.eql(u8, cmp, "__exit__")) {
        ret = try c_alloc.dupe(u8, reg);
    } else if (std.mem.indexOf(u8, cmp, ret_slice)) |_| {
        ret = try regs.get_ret_register(c_alloc, rk);
    } else if (std.mem.indexOf(u8, cmp, exit_slice)) |_| {
        ret = try regs.get_exit_register(c_alloc, rk);
    } else if (std.mem.indexOf(u8, cmp, "(%ar")) |idx| {
        const arg_reg = try regs.get_arg_register(c_alloc, cmp[idx + 3 ..], rk);
        if (mem_offset >= 0) {
            ret = try std.fmt.allocPrint(c_alloc, "{d}({s})", .{ mem_offset, arg_reg });
        } else {
            ret = try std.fmt.allocPrint(c_alloc, "({s}, {s}, {d})", .{ arg_reg, reg_offset, mult });
        }
    } else if (std.mem.indexOf(u8, cmp, "%ar")) |idx| {
        ret = try regs.get_arg_register(c_alloc, cmp[idx + 3 ..], rk);
    } else if (std.mem.indexOf(u8, cmp, "%pr")) |idx| {
        ret = try regs.get_param_register(c_alloc, cmp[idx + 3 ..], rk);
    } else if (std.mem.indexOf(u8, cmp, "%tr")) |idx| {
        ret = try regs.get_temp_register(c_alloc, cmp[idx + 3 ..], rk);
    } else if (std.mem.indexOf(u8, cmp, "$x")) |idx| {
        ret = try std.fmt.allocPrint(c_alloc, "_double_{s}", .{cmp[idx + 2 ..]});
    } else if (cmp[0] == '$') {
        ret = try c_alloc.dupe(u8, reg[1..]);
    } else if (std.mem.eql(u8, cmp, "errno")) {
        ret = try c_alloc.dupe(u8, reg);
    } else if (std.mem.eql(u8, cmp, "")) {
        ret = try c_alloc.dupe(u8, reg);
    } else if (try is_on_stack(m_offset.out_str, tac_func) and
        !std.mem.eql(u8, std.mem.span(tac_func.name), "global"))
    {
        if (mem_offset == 0) {
            ret = try std.fmt.allocPrint(c_alloc, "{s}(sp)", .{cmp});
        } else if (mem_offset > 0) {
            ret = try std.fmt.allocPrint(c_alloc, "{s}+{d}(sp)", .{ cmp, mem_offset });
        } else {
            ret = try std.fmt.allocPrint(c_alloc, "{s}(sp, {s}, {d})", .{ cmp, reg_offset, mult });
        }
    } else if (try is_on_stack(m_offset.out_str, tac_func) and
        std.mem.eql(u8, std.mem.span(tac_func.name), "global"))
    {
        if (mem_offset == 0) {
            ret = try std.fmt.allocPrint(c_alloc, "{s}", .{cmp});
        } else if (mem_offset > 0) {
            ret = try std.fmt.allocPrint(c_alloc, "{s}+{d}", .{ cmp, mem_offset });
        } else {
            // TODO;
            ret = try std.fmt.allocPrint(c_alloc, "{s}(sp, {s}, {d})", .{ cmp, reg_offset, mult });
        }
    }

    if (ret) |r| {
        return r;
    } else {
        return try c_alloc.dupe(u8, reg);
    }
}

pub fn convert_regs(self: *Emitter, tp: *?*c.struct_tac, lowest: *c.struct_tac_func, global: ?*c.struct_tac_func) !void {
    const ignore_op = [_][]const u8{
        "dbg",      "rep", "add_stack", "sub_stack",
        "L",        "je",  "jne",       "jmp",
        "__exit__",
    };
    const ignore_l = [_][]const u8{ "__exit__", "__real2int__" };
    if (tp.*) |tac| {
        cmp: {
            for (ignore_op) |ig| {
                if (c_str_cmp(tac.op, ig)) {
                    break :cmp;
                }
            }
            for (ignore_l) |ig| {
                if (c_str_cmp(tac.l, ig)) {
                    break :cmp;
                }
            }
            const c_alloc = std.heap.c_allocator;
            var new_l = try convert_reg(self, c_alloc, std.mem.span(tac.l), lowest);
            if (c_str_cmp(tac.l, new_l)) {
                c_alloc.free(new_l);
                new_l = try convert_reg(self, c_alloc, std.mem.span(tac.l), global);
            }
            std.c.free(tac.l);
            tac.l = try c_alloc.dupeSentinel(u8, new_l, 0);

            var new_r = try convert_reg(self, c_alloc, std.mem.span(tac.r), lowest);
            if (c_str_cmp(tac.r, new_r)) {
                c_alloc.free(new_r);
                new_r = try convert_reg(self, c_alloc, std.mem.span(tac.r), global);
            }
            std.c.free(tac.r);
            tac.r = try c_alloc.dupeSentinel(u8, new_r, 0);

            c_alloc.free(new_l);
            c_alloc.free(new_r);
        }
        try convert_regs(self, &tac.next, lowest, global);
    }
}
