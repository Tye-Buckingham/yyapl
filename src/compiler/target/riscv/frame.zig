//! Stack frame and static data layout.
const std = @import("std");
const c = @import("c");

const Emitter = @import("Emitter.zig");
const util = @import("util.zig");

const c_str_cmp = util.c_str_cmp;

pub fn emit_stack(self: *Emitter, s: ?*c.struct_tac_stack, w: *std.Io.Writer) usize {
    _ = self;
    var stack_size: usize = 0;
    var size: usize = 0;
    var mult: u8 = 0;
    if (s) |stack| {
        var n: ?*c.struct_tac = stack.declares;
        while (n) |node| : (n = if (node.next) |next| next else null) {
            const op: usize = std.fmt.parseInt(usize, std.mem.span(node.op), 10) catch |err| {
                std.debug.print("Error parsing int {s}: {any}\n", .{ std.mem.span(node.op), err });
                continue;
            };
            if (c_str_cmp(node.r, "byte")) {
                mult = 8; // TODO
            } else if (c_str_cmp(node.r, "int")) {
                mult = 8;
            } else if (c_str_cmp(node.r, "fn")) {
                mult = 8;
            } else if (c_str_cmp(node.r, "real")) {
                mult = 16;
            }
            size = @abs(mult * op);
            stack_size += size;
            w.print(".equ {s}, {d}\n", .{ std.mem.span(node.l), stack_size }) catch continue;

            w.flush() catch {
                std.debug.print("Stack section flush failed \n", .{});
            };
        }
    }
    // locals end at most 16 bytes past stack_size, then 16 for ra/s0;
    // sp must stay 16-byte aligned
    return (stack_size + 32 + 15) & ~@as(usize, 0xF);
}

pub fn emit_static(self: *Emitter, s: ?*c.struct_tac_stack, w: *std.Io.Writer) void {
    _ = self;
    if (s) |stack| {
        var n: ?*c.struct_tac = stack.declares;
        while (n) |node| {
            const count: usize = std.fmt.parseInt(usize, std.mem.span(node.op), 10) catch |err| {
                std.debug.print("Error parsing int {s}: {any}\n", .{ std.mem.span(node.op), err });
                return;
            };
            if (count == 0) {
                std.debug.print("0 length var!\n", .{});
                return;
            }

            if (c_str_cmp(node.r, "byte")) {
                w.print("{s}:\n", .{std.mem.span(node.l)}) catch return;
                _ = w.write("\t.quad ") catch return;
                for (0..count - 1) |_| {
                    _ = w.write("0, ") catch return;
                }
                _ = w.write("0\n\n") catch return;
            } else if (c_str_cmp(node.r, "int")) {
                w.print("{s}:\n", .{std.mem.span(node.l)}) catch return;
                _ = w.write("\t.quad ") catch return;
                for (0..count - 1) |_| {
                    _ = w.write("0, ") catch return;
                }
                _ = w.write("0\n\n") catch return;
            } else if (c_str_cmp(node.r, "real")) {
                w.print("{s}:\n", .{std.mem.span(node.l)}) catch return;
                _ = w.write("\t.double ") catch return;
                const sub: ?usize = std.mem.indexOf(u8, std.mem.span(node.l), "_double_");
                for (0..count - 1) |_| {
                    if (sub) |idx| {
                        const val_str = std.mem.span(node.l)[idx + 8 ..];
                        const val: f64 = std.fmt.parseFloat(f64, val_str) catch 0.0;
                        w.print("{d}, ", .{val}) catch return;
                    } else {
                        _ = w.write("0, ") catch return;
                    }
                }

                if (sub) |idx| {
                    const val_str = std.mem.span(node.l)[idx + 8 ..];
                    const val: f64 = std.fmt.parseFloat(f64, val_str) catch 0.0;
                    w.print("{d}\n\n", .{val}) catch return;
                } else {
                    _ = w.write("0\n\n") catch return;
                }
            }
            w.flush() catch {
                std.debug.print("Stack section flush failed \n", .{});
            };
            n = if (node.next) |next| next else null;
        }
    }
    return;
}
