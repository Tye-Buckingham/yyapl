//! RISC-V backend entry point, called from `compile()` in C.
//! The work happens in Emitter.zig and the stage files it pulls in.
const std = @import("std");

// generated from tac.h by `zig translate-c` (see Makefile), @cImport was removed in zig 0.17
const c = @import("c");

const Emitter = @import("Emitter.zig");

export fn riscv_emit(fname: [*:0]const u8, tf: ?*c.struct_tac_func) c_int {
    std.debug.print("Compiling to {s}\n", .{fname});

    const emitter = Emitter.init(fname, tf);

    if (emitter) |e| {
        defer e.deinit();
        var w: *std.Io.Writer = &e.obj_file.interface;
        defer w.flush() catch {};
        w.print("\t.file 1 \"{s}\"\n", .{fname}) catch return 1;
        e.backpatch(tf, tf) catch |err| {
            std.debug.print("Backpatch failed: {any}\n", .{err});
            return 1;
        };
        e.emit_func(tf, w) catch {
            std.debug.print("rv emit failed\n", .{});
            return 1;
        };
        std.debug.print("Emitter success\n", .{});
        return 0;
    }

    std.debug.print("Emitter failed to init\n", .{});
    return 1;
}
