//! The RISC-V emitter: output state plus the methods that drive each stage.
//! Stage methods are implemented in their own files and aliased here, so
//! they are still called as `self.backpatch(...)` etc.
const std = @import("std");
const c = @import("c");

const convert = @import("convert.zig");
const frame = @import("frame.zig");
const isel = @import("isel.zig");
const lower = @import("lower.zig");
const util = @import("util.zig");

const Emitter = @This();
const c_str_cmp = util.c_str_cmp;

fp_thread: *std.Io.Threaded,
obj_file: std.Io.File.Writer,
fp: std.Io.File,
io: std.Io,
tf: ?*c.struct_tac_func,
buf: []u8,
loop_n: usize,

// stages
pub const convert_regs = convert.convert_regs;
pub const backpatch = lower.backpatch;
pub const emit_tacs = isel.emit_tacs;
pub const emit_stack = frame.emit_stack;
pub const emit_static = frame.emit_static;

fn get_file(fname: []const u8) ?struct { fp: std.Io.File, io: std.Io, t: *std.Io.Threaded } {
    var threaded = std.heap.page_allocator.create(std.Io.Threaded) catch return null;
    threaded.* = .init_single_threaded;
    const io = threaded.io();
    const dir = std.Io.Dir.cwd();
    const file = std.Io.Dir.createFile(dir, io, fname, .{}) catch |err| {
        std.debug.print("Failed to create file: {any}\n", .{err});
        std.heap.page_allocator.destroy(threaded);
        return null;
    };
    return .{ .fp = file, .io = io, .t = threaded };
}

pub fn init(fname: [*:0]const u8, tf: ?*c.struct_tac_func) ?*Emitter {
    const e = std.heap.page_allocator.create(Emitter) catch return null;

    if (get_file(std.mem.span(fname))) |of| {
        e.* = Emitter{
            .fp_thread = of.t,
            .fp = of.fp,
            .io = of.io,
            .buf = undefined,
            .obj_file = undefined,
            .tf = tf,
            .loop_n = 0,
        };

        const buf = std.heap.page_allocator.alloc(u8, 4096) catch {
            std.heap.page_allocator.destroy(e);
            return null;
        };
        e.buf = buf;

        e.obj_file = e.fp.writer(e.io, e.buf);

        return e;
    }
    std.heap.page_allocator.destroy(e);
    return null;
}

pub fn deinit(self: *Emitter) void {
    var w = &self.obj_file.interface;
    w.flush() catch {
        std.debug.print("Flush failed\n", .{});
    };
    self.fp.close(self.io);
    std.heap.page_allocator.free(self.buf);
}

pub fn emit_func(self: *Emitter, f: ?*c.struct_tac_func, w: *std.Io.Writer) !void {
    if (f) |func| {
        std.debug.print("riscv emitting {s}\n", .{func.name});
        var stack_size: usize = 0;
        if (c_str_cmp(func.name, "global")) {
            _ = w.write("\n\t.globl _start\n\t.section .data\n\n") catch return;
            _ = w.write("\n.balign 16\n\n") catch return;
            self.emit_static(func.stack, w);
            _ = w.write("\n\t.section .text\n\n") catch return;
        } else {
            stack_size = self.emit_stack(func.stack, w);
            w.print("\n{s}:\n", .{std.mem.span(func.name)}) catch return;
            w.print("\taddi sp, sp, -{d}\n", .{stack_size}) catch return;
            w.print("\tsd ra, {d}(sp)\n", .{stack_size - 8}) catch return;
            w.print("\tsd s0, {d}(sp)\n", .{stack_size - 16}) catch return;
            try self.emit_tacs(func.stms, func.stack, w);
            if (c_str_cmp(func.name, "_start")) {
                _ = w.write("\tli a7, 93\n") catch return;
                _ = w.write("\tecall\n") catch return;
            } else {
                _ = w.print("\tld ra, {d}(sp)\n", .{stack_size - 8}) catch return;
                _ = w.print("\tld s0, {d}(sp)\n", .{stack_size - 16}) catch return;
                _ = w.print("\taddi sp, sp, {d}\n", .{stack_size}) catch return;
                _ = w.write("\tret\n\n") catch return;
            }
        }
        w.flush() catch {};
        try emit_func(self, func.next, w);
    }

    return;
}
