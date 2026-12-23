//! RISC-V register model: register tables, classification, and mapping
//! TAC register numbers to RISC-V registers.
const std = @import("std");

const util = @import("util.zig");

// TODO: use calling conventions, currently uses all regs (except scratch) the same
const temp_regs = [_][]const u8{ "x7", "x28", "x29", "x30", "x31" };
const saved_regs = [_][]const u8{ "x9", "x18", "x19", "x20", "x21", "x22", "x23", "x24", "x25", "x26", "x27" };
const arg_regs = [_][]const u8{ "x12", "x13", "x14", "x15", "x16", "x17" };
const ret_regs = [_][]const u8{ "x10", "x11" };

const fp_temp_regs = [_][]const u8{ "f0", "f1", "f2", "f3", "f4", "f7", "f28", "f29", "f30", "f31" };
const fp_saved_regs = [_][]const u8{ "f9", "f18", "f19", "f20", "f21", "f22", "f23", "f24", "f25", "f26", "f27" };
const fp_arg_regs = [_][]const u8{ "f12", "f13", "f14", "f15", "f16", "f17" };
const fp_ret_regs = [_][]const u8{ "f10", "f11" };

const regs = temp_regs ++ saved_regs ++ arg_regs ++ ret_regs;
const fp_regs = fp_temp_regs ++ fp_saved_regs ++ fp_arg_regs ++ fp_ret_regs;
const all_regs = regs ++ fp_regs ++ .{ "x5", "x6", "f5", "f6" };

pub const RegKind = enum { REG_BYTE, REG_INT, REG_REAL, REG_FN, NOT_REG };
/// Which side of an operation a scratch register is for.
pub const HS = enum { R, L, B, N };

pub fn get_temp_register(allocator: std.mem.Allocator, n: []const u8, rk: RegKind) ![]const u8 {
    const num: usize = @intCast(util.atoi(n));
    switch (rk) {
        RegKind.REG_BYTE, RegKind.REG_INT, RegKind.REG_FN => {
            if (num < regs.len) {
                return allocator.dupe(u8, regs[num]);
            }
        },
        RegKind.REG_REAL => {
            if (num < fp_regs.len) {
                return allocator.dupe(u8, fp_regs[num]);
            }
        },
        else => {
            return allocator.dupe(u8, "");
        },
    }
    return std.fmt.allocPrint(allocator, "%spillt_{d}", .{num});
}

pub fn get_arg_register(allocator: std.mem.Allocator, n: []const u8, rk: RegKind) ![]const u8 {
    const num: usize = @intCast(util.atoi(n));
    switch (rk) {
        RegKind.REG_BYTE, RegKind.REG_INT, RegKind.REG_FN => {
            if (num < regs.len) {
                return allocator.dupe(u8, regs[num]);
            }
        },
        RegKind.REG_REAL => {
            if (num < fp_regs.len) {
                return allocator.dupe(u8, fp_regs[num]);
            }
        },
        else => {
            return std.fmt.allocPrint(allocator, "%spillar_{d}", .{num});
        },
    }
    return std.fmt.allocPrint(allocator, "%spillar_{d}", .{num});
}

pub fn get_param_register(allocator: std.mem.Allocator, n: []const u8, rk: RegKind) ![]const u8 {
    const num = try std.fmt.parseInt(usize, n, 10);
    switch (rk) {
        RegKind.REG_BYTE, RegKind.REG_INT, RegKind.REG_FN => {
            if (num < regs.len) {
                return allocator.dupe(u8, regs[num]);
            }
        },
        RegKind.REG_REAL => {
            if (num < fp_regs.len) {
                return allocator.dupe(u8, fp_regs[num]);
            }
        },
        else => {
            return allocator.dupe(u8, "");
        },
    }
    return std.fmt.allocPrint(allocator, "%spillpr_{d}", .{num});
}

pub fn get_ret_register(allocator: std.mem.Allocator, rk: RegKind) ![]const u8 {
    switch (rk) {
        RegKind.REG_BYTE, RegKind.REG_INT, RegKind.REG_FN => {
            return allocator.dupe(u8, ret_regs[0]);
        },
        RegKind.REG_REAL => {
            return allocator.dupe(u8, fp_ret_regs[0]);
        },
        else => {
            return allocator.dupe(u8, "");
        },
    }
}

pub fn get_exit_register(allocator: std.mem.Allocator, rk: RegKind) ![]const u8 {
    return get_ret_register(allocator, rk);
}

pub fn is_reg(operand: []const u8) bool {
    for (all_regs) |r| {
        if (std.mem.eql(u8, operand, r)) {
            return true;
        }
    }
    return false;
}

pub fn is_imm(operand: []const u8) bool {
    if (operand.len == 0) {
        return false;
    }

    if (operand.len > 2 and (operand[0] == '0') and (operand[1] == 'x' or operand[1] == 'X')) {
        if (std.fmt.parseInt(u64, operand[2..], 16)) |_| {
            return true;
        } else |_| {
            return false;
        }
    }

    if (std.fmt.parseInt(i64, operand, 10)) |_| {
        return true;
    } else |_| {}

    if (std.fmt.parseFloat(f64, operand)) |_| {
        return true;
    } else |_| {}

    return false;
}

pub fn get_matching_scratch(allocator: std.mem.Allocator, reg: []const u8, hs: HS) ![]const u8 {
    if (is_reg(reg) and reg[0] == 'f') {
        switch (hs) {
            HS.R => {
                return allocator.dupe(u8, "f6");
            },
            else => {
                return allocator.dupe(u8, "f5");
            },
        }
    } else {
        switch (hs) {
            HS.R => {
                return allocator.dupe(u8, "x6");
            },
            else => {
                return allocator.dupe(u8, "x5");
            },
        }
    }
}
