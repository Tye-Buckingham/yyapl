const std = @import("std");

const c = @cImport({
    @cInclude("tac.h");
});

const temp_regs = [_][]const u8{ "x6", "x7", "x28", "x29", "x30", "x31" };
const saved_regs = [_][]const u8{ "x9", "x18", "x19", "x20", "x21", "x22", "x23", "x24", "x25", "x26", "x27" };
const arg_regs = [_][]const u8{ "x12", "x13", "x14", "x15", "x16", "x17" };
const ret_regs = [_][]const u8{ "x10", "x11" };

const fp_temp_regs = [_][]const u8{ "f0", "f1", "f2", "f3", "f4", "f6", "f7", "f28", "f29", "f30", "f31" };
const fp_saved_regs = [_][]const u8{ "f8", "f9", "f18", "f19", "f20", "f21", "f22", "f23", "f24", "f25", "f26", "f27" };
const fp_arg_regs = [_][]const u8{ "f12", "f13", "f14", "f15", "f16", "f17" };
const fp_ret_regs = [_][]const u8{ "f10", "f11" };

const regs = temp_regs ++ saved_regs ++ arg_regs ++ ret_regs;
const fp_regs = fp_temp_regs ++ fp_saved_regs ++ fp_arg_regs ++ fp_ret_regs;
const all_regs = regs ++ fp_regs;

const RegKind = enum { REG_BYTE, REG_INT, REG_REAL, REG_FN, NOT_REG };

const Emitter = struct {
    fp_thread: *std.Io.Threaded,
    obj_file: std.Io.File.Writer,
    fp: std.Io.File,
    io: std.Io,
    tf: ?*c.struct_tac_func,
    buf: []u8,
    loop_n: usize,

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

    fn c_str_cmp(c_str: [*:0]const u8, cmp: []const u8) bool {
        return std.mem.eql(u8, std.mem.span(c_str), cmp);
    }

    fn get_temp_register(allocator: std.mem.Allocator, n: []const u8, rk: RegKind) ![]const u8 {
        const num = std.fmt.parseInt(usize, n, 10) catch {
            std.debug.print("get temp: Failed to parse {s}\n", .{n});
            return error.InvalidCharacter;
        };
        switch (rk) {
            RegKind.REG_BYTE, RegKind.REG_INT, RegKind.REG_FN => {
                if (num < temp_regs.len) {
                    return allocator.dupe(u8, temp_regs[num]);
                }
            },
            RegKind.REG_REAL => {
                if (num < fp_temp_regs.len) {
                    return allocator.dupe(u8, fp_temp_regs[num]);
                }
            },
            else => {
                return allocator.dupe(u8, "");
            },
        }
        return std.fmt.allocPrint(allocator, "%spillt_{d}", .{num});
    }

    fn get_arg_register(allocator: std.mem.Allocator, n: []const u8, rk: RegKind) ![]const u8 {
        const num = std.fmt.parseInt(usize, n, 10) catch {
            std.debug.print("get arg: Failed to parse {s}\n", .{n});
            return error.InvalidCharacter;
        };
        switch (rk) {
            RegKind.REG_BYTE, RegKind.REG_INT, RegKind.REG_FN => {
                if (num < temp_regs.len) {
                    return allocator.dupe(u8, arg_regs[num]);
                }
            },
            RegKind.REG_REAL => {
                if (num < fp_temp_regs.len) {
                    return allocator.dupe(u8, fp_arg_regs[num]);
                }
            },
            else => {
                return std.fmt.allocPrint(allocator, "%spillar_{d}", .{num});
            },
        }
        return std.fmt.allocPrint(allocator, "%spillar_{d}", .{num});
    }

    fn get_param_register(allocator: std.mem.Allocator, n: []const u8, rk: RegKind) ![]const u8 {
        const num = try std.fmt.parseInt(usize, n, 10);
        switch (rk) {
            RegKind.REG_BYTE, RegKind.REG_INT, RegKind.REG_FN => {
                if (num < temp_regs.len) {
                    return allocator.dupe(u8, temp_regs[num]);
                }
            },
            RegKind.REG_REAL => {
                if (num < fp_temp_regs.len) {
                    return allocator.dupe(u8, fp_temp_regs[num]);
                }
            },
            else => {
                return allocator.dupe(u8, "");
            },
        }
        return std.fmt.allocPrint(allocator, "%spillpr_{d}", .{num});
    }

    fn get_ret_register(allocator: std.mem.Allocator, rk: RegKind) ![]const u8 {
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

    fn get_exit_register(allocator: std.mem.Allocator, rk: RegKind) ![]const u8 {
        _ = rk;
        return allocator.dupe(u8, "exit_reg");
    }

    fn get_matching_scratch(allocator: std.mem.Allocator, reg: []const u8) ![]const u8 {
        if (reg[0] == 'x') {
            return allocator.dupe(u8, "x5");
        } else {
            return allocator.dupe(u8, "f5");
        }
    }

    fn get_scratch_register(allocator: std.mem.Allocator, reg: []const u8) ![]const u8 {
        // TODO;
        if (std.mem.indexOf(u8, reg, "int_")) |_| {
            return allocator.dupe(u8, "x5");
        } else if (std.mem.indexOf(u8, reg, "byte_")) |_| {
            return allocator.dupe(u8, "x5");
        } else {
            return allocator.dupe(u8, "x5");
        }
    }

    fn needs_scratch(t: *c.struct_tac) bool {
        const not_required = [_][]const u8{ "call", "calli", "je", "jne", "[jne]", "[je]" };
        for (not_required) |nr| {
            if (c_str_cmp(t.op, nr)) {
                return false;
            }
        }
        var l_reg: bool = false;
        var r_reg_or_imm: bool = true;
        _ = std.fmt.parseInt(isize, std.mem.span(t.r), 10) catch {
            r_reg_or_imm = false;
        };
        for (all_regs) |r| {
            if (c_str_cmp(t.l, r)) {
                l_reg = true;
            }
            if (c_str_cmp(t.r, r)) {
                r_reg_or_imm = true;
            }
            if (l_reg and r_reg_or_imm) {
                return false;
            }
        }

        // mv or ld is fine if only one is reg or imm
        std.debug.print("needs scratch: {s} {s} {s}\n", .{ std.mem.span(t.l), std.mem.span(t.op), std.mem.span(t.r) });
        return true;
    }

    fn get_scratch_move(allocator: std.mem.Allocator, t: *c.struct_tac) !*c.struct_tac {
        const mv: *c.struct_tac = c.Tac();
        const scr_reg = try Emitter.get_scratch_register(allocator, std.mem.span(t.r));
        defer allocator.free(scr_reg);
        mv.op = try allocator.dupeZ(u8, "=");
        mv.l = try allocator.dupeZ(u8, scr_reg);
        mv.r = try allocator.dupeZ(u8, std.mem.span(t.r));

        std.c.free(t.r);
        t.r = try allocator.dupeZ(u8, std.mem.span(mv.l));
        return mv;
    }

    fn get_mem_offset(allocator: std.mem.Allocator, input: []const u8) !struct { offset: usize, out_str: []const u8 } {
        if (input.len == 0) {
            return .{ .offset = 0, .out_str = try allocator.dupe(u8, "") };
        }
        const plus = std.mem.indexOf(u8, input, "+") orelse return .{ .offset = 0, .out_str = try allocator.dupe(u8, input) };
        const offset: []const u8 = input[plus..];
        const reg: []const u8 = input[0..plus];
        var mult: u8 = 0;
        const is_byte = std.mem.indexOf(u8, offset, "byte");
        const is_int = std.mem.indexOf(u8, offset, "int");
        if (is_byte) |_| {
            mult = 1;
        } else if (is_int) |_| {
            mult = 8;
        } else {
            mult = 16;
        }
        var digit_idx: usize = 0;
        for (offset, 0..) |b, i| {
            if (std.ascii.isDigit(b)) {
                digit_idx = i;
            }
        }
        const num = std.fmt.parseInt(usize, offset[digit_idx..], 10) catch {
            std.debug.print("Failed to parse {s}, {s}[{d}..]\n", .{ offset[digit_idx..], offset, digit_idx });
            return error.InvalidCharacter;
        };
        return .{ .offset = num * mult, .out_str = try allocator.dupe(u8, reg) };
    }

    fn get_mem_reg_offset(allocator: std.mem.Allocator, input: []const u8) !struct { offset: usize, out_str: []const u8 } {
        if (input.len == 0) {
            return .{ .offset = 0, .out_str = try allocator.dupe(u8, "") };
        }
        const plus = std.mem.indexOf(u8, input, "+") orelse return .{ .offset = 0, .out_str = try allocator.dupe(u8, "") };
        const offset: []const u8 = input[plus..];
        const reg: []const u8 = input[0..plus];
        var mult: u8 = 0;
        const is_byte = std.mem.indexOf(u8, offset, "byte");
        const is_int = std.mem.indexOf(u8, offset, "int");
        if (is_byte) |_| {
            mult = 1;
        } else if (is_int) |_| {
            mult = 8;
        } else {
            mult = 16;
        }
        return .{ .offset = mult, .out_str = try allocator.dupe(u8, reg) };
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
            reg_offset = try self.convert_reg(c_alloc, temp, tac_func);
            c_alloc.free(temp);
        }
        defer c_alloc.free(reg_offset);

        const m_offset = try get_mem_offset(c_alloc, reg);
        const mem_offset = m_offset.offset;
        var cmp = m_offset.out_str;
        defer c_alloc.free(m_offset.out_str);

        var rk: RegKind = RegKind.NOT_REG;
        if (std.mem.indexOf(u8, reg, "int_")) |idx| {
            cmp = reg[idx..];
            rk = RegKind.REG_INT;
        } else if (std.mem.indexOf(u8, reg, "byte_")) |idx| {
            cmp = reg[idx..];
            rk = RegKind.REG_BYTE;
        } else if (std.mem.indexOf(u8, reg, "real_")) |idx| {
            cmp = reg[idx..];
            rk = RegKind.REG_REAL;
        } else if (std.mem.indexOf(u8, reg, "fn_")) |idx| {
            cmp = reg[idx..];
            rk = RegKind.REG_INT;
        }

        var ret_reg: [16]u8 = undefined;
        var exit_reg: [16]u8 = undefined;
        _ = try std.fmt.bufPrint(&ret_reg, "%tr{d}", .{c.get_ret_reg()});
        _ = try std.fmt.bufPrint(&exit_reg, "%tr{d}", .{c.get_exit_reg()});

        if (cmp.len == 0) {
            ret = try c_alloc.dupe(u8, reg);
        } else if (std.mem.eql(u8, cmp, "__exit__")) {
            ret = try c_alloc.dupe(u8, reg);
        } else if (std.mem.indexOf(u8, cmp, &ret_reg)) |_| {
            ret = try get_ret_register(c_alloc, rk);
        } else if (std.mem.indexOf(u8, cmp, &exit_reg)) |_| {
            ret = try get_exit_register(c_alloc, rk);
        } else if (std.mem.indexOf(u8, cmp, "(%ar")) |idx| {
            const arg_reg = try get_arg_register(c_alloc, cmp[idx + 3 ..], rk);
            if (mem_offset >= 0) {
                ret = try std.fmt.allocPrint(c_alloc, "{d}({s})", .{ mem_offset, arg_reg });
            } else {
                ret = try std.fmt.allocPrint(c_alloc, "({s}, {s}, {d}", .{ arg_reg, reg_offset, mult });
            }
        } else if (std.mem.indexOf(u8, cmp, "%ar")) |idx| {
            ret = try get_arg_register(c_alloc, cmp[idx + 3 ..], rk);
        } else if (std.mem.indexOf(u8, cmp, "%pr")) |idx| {
            ret = try get_param_register(c_alloc, cmp[idx + 3 ..], rk);
        } else if (std.mem.indexOf(u8, cmp, "%tr")) |idx| {
            ret = try get_temp_register(c_alloc, cmp[idx + 3 ..], rk);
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
                ret = try std.fmt.allocPrint(c_alloc, "{s}(x8)", .{reg});
            } else if (mem_offset > 0) {
                ret = try std.fmt.allocPrint(c_alloc, "{s}+{d}(x8)", .{ reg, mem_offset });
            } else {
                ret = try std.fmt.allocPrint(c_alloc, "{s}(x8, {s}, {d})", .{ reg, reg_offset, mult });
            }
        } else if (try is_on_stack(m_offset.out_str, tac_func) and
            std.mem.eql(u8, std.mem.span(tac_func.name), "global"))
        {
            if (mem_offset == 0) {
                ret = try std.fmt.allocPrint(c_alloc, "{s}", .{reg});
            } else if (mem_offset > 0) {
                ret = try std.fmt.allocPrint(c_alloc, "{s}+{d}", .{ reg, mem_offset });
            } else {
                ret = try std.fmt.allocPrint(c_alloc, "{s}({s}, {d})", .{ reg, reg_offset, mult });
            }
        }

        if (ret) |r| {
            return r;
        } else {
            return try c_alloc.dupe(u8, reg);
        }
    }

    fn convert_regs(self: *Emitter, tp: *?*c.struct_tac, lowest: *c.struct_tac_func, global: ?*c.struct_tac_func) !void {
        const ignore_op = [_][]const u8{
            "dbg", "rep", "add_stack", "sub_stack",
            "L",   "je",  "jne",       "__exit__",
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
                var new_l = try self.convert_reg(c_alloc, std.mem.span(tac.l), lowest);
                if (c_str_cmp(tac.l, new_l)) {
                    c_alloc.free(new_l);
                    new_l = try self.convert_reg(c_alloc, std.mem.span(tac.l), global);
                }
                std.c.free(tac.l);
                tac.l = try c_alloc.dupeZ(u8, new_l);

                var new_r = try self.convert_reg(c_alloc, std.mem.span(tac.r), lowest);
                if (c_str_cmp(tac.r, new_r)) {
                    c_alloc.free(new_r);
                    new_r = try self.convert_reg(c_alloc, std.mem.span(tac.r), global);
                }
                std.c.free(tac.r);
                tac.r = try c_alloc.dupeZ(u8, new_r);

                c_alloc.free(new_l);
                c_alloc.free(new_r);
            }
            try self.convert_regs(&tac.next, lowest, global);
        }
    }

    fn backpatch(self: *Emitter, tf: ?*c.struct_tac_func, global: ?*c.struct_tac_func) !void {
        if (tf) |tac_func| {
            const allocator = std.heap.c_allocator;
            var curr: ?*c.struct_tac = tac_func.stms;
            var prev: ?*c.struct_tac = null;
            try self.convert_regs(&curr, tac_func, global);
            curr = tac_func.stms;

            while (curr) |current| {

                // handles spills

                if (needs_scratch(current)) {
                    const mv = try Emitter.get_scratch_move(allocator, current);
                    if (prev) |p| {
                        p.next = mv;
                    } // TODO:
                    mv.next = curr;
                }

                prev = curr;
                curr = if (current.next) |next| next else null;
            }
            try self.backpatch(tac_func.next, global);
        }
    }

    fn emit_tacs(self: *Emitter, t: ?*c.struct_tac, ts: ?*c.struct_tac_stack, w: *std.Io.Writer) void {
        if (t) |tac| {
            if (c_str_cmp(tac.op, "==")) {
                // no newline, wait for following label
                w.print("\t{s} {s}, {s}, ", .{ "beq", std.mem.span(tac.l), std.mem.span(tac.r) }) catch return;
            } else if (c_str_cmp(tac.op, "!=")) {
                // no newline, wait for following label
                w.print("\t{s} {s}, {s}, ", .{ "bne", std.mem.span(tac.l), std.mem.span(tac.r) }) catch return;
            } else if (c_str_cmp(tac.op, "je")) {
                // add label and newline to above
                w.print("{s}\n", .{std.mem.span(tac.l)}) catch return;
            } else if (c_str_cmp(tac.op, "jne")) {
                // add label and newline to above
                w.print("{s}\n", .{std.mem.span(tac.l)}) catch return;
            } else if (c_str_cmp(tac.op, "=")) {
                const rhs = std.mem.span(tac.r);

                var is_l_reg = false;
                for (all_regs) |r| {
                    if (c_str_cmp(rhs, r)) {
                        is_l_reg = true;
                        break;
                    }
                }
                var is_r_reg = false;
                for (all_regs) |r| {
                    if (c_str_cmp(rhs, r)) {
                        is_r_reg = true;
                        break;
                    }
                }
                const is_r_imm = std.fmt.parseInt(isize, rhs, 10) catch null != null;
                //const is_mem = !is_reg and !is_imm;

                if (is_r_imm) {
                    w.print("\tli {s}, {s}\n", .{
                        std.mem.span(tac.l),
                        rhs,
                    }) catch return;
                } else if (is_l_reg and is_r_reg) {
                    w.print("\tmv {s}, {s}\n", .{
                        std.mem.span(tac.l),
                        rhs,
                    }) catch return;
                } else if (is_l_reg) {
                    w.print("\tlw {s}, {s}\n", .{
                        std.mem.span(tac.l), std.mem.span(tac.r),
                    }) catch return;
                } else if (is_r_reg) {
                    w.print("\tsw {s}, {s}\n", .{
                        std.mem.span(tac.l), std.mem.span(tac.r),
                    }) catch return;
                }
            } else if (c_str_cmp(tac.op, "=&")) {
                // pseudo
                w.print("\t{s} {s}, {s}\n", .{ "la", std.mem.span(tac.l), std.mem.span(tac.r) }) catch return;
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
                w.print("\t{s}\n", .{std.mem.span(tac.l)}) catch return;
            } else if (c_str_cmp(tac.op, "+")) {
                var is_imm: bool = true;
                _ = std.fmt.parseInt(i64, std.mem.span(tac.r), 10) catch {
                    is_imm = false;
                };
                if (is_imm) {
                    w.print("\t{s} {s}, x0, {s}\n", .{ "addi", std.mem.span(tac.l), std.mem.span(tac.r) }) catch return;
                } else {
                    w.print("\t{s} {s}, x0, {s}\n", .{ "add", std.mem.span(tac.l), std.mem.span(tac.r) }) catch return;
                }
            } else if (c_str_cmp(tac.op, "-")) {
                var is_imm: bool = true;
                _ = std.fmt.parseInt(i64, std.mem.span(tac.r), 10) catch {
                    is_imm = false;
                };
                if (is_imm) {
                    const val = std.fmt.parseInt(i64, std.mem.span(tac.r), 10) catch return;
                    if (val < 0) {
                        w.print("\t{s} {s}, x0, {s}\n", .{ "addi", std.mem.span(tac.l), std.mem.span(tac.r) }) catch return;
                    } else {
                        w.print("\t{s}, {s}, x0, {s}\n", .{ "sub", std.mem.span(tac.l), std.mem.span(tac.r) }) catch return;
                    }
                } else {
                    w.print("\t{s}, {s}, x0, {s}\n", .{ "sub", std.mem.span(tac.l), std.mem.span(tac.r) }) catch return;
                }
            } else if (c_str_cmp(tac.op, "*")) {
                // TODO: TAC is too x86 specific
            } else if (c_str_cmp(tac.op, "/")) {
                // TODO: above
            } else if (c_str_cmp(tac.op, "call")) {
                // TODO: TAC is too x86 specific
            } else if (c_str_cmp(tac.op, "calli")) {
                // TODO: above
            }

            w.flush() catch {
                std.debug.print("Stack section flush failed \n", .{});
            };
            self.emit_tacs(tac.next, ts, w);
        }
    }

    fn emit_stack(self: *Emitter, s: ?*c.struct_tac_stack, w: *std.Io.Writer) usize {
        _ = self;
        var stack_size: usize = 0;
        var arg_spill_size: usize = 8;
        var size: usize = 0;
        var mult: u8 = 0;
        if (s) |stack| {
            var n: ?*c.struct_tac = stack.declares;
            while (n) |node| {
                const op: usize = std.fmt.parseInt(usize, std.mem.span(node.op), 10) catch |err| {
                    std.debug.print("Error parsing int {s}: {any}\n", .{ std.mem.span(node.op), err });
                    continue;
                };
                if (c_str_cmp(node.r, "byte")) {
                    mult = 1;
                } else if (c_str_cmp(node.r, "int")) {
                    mult = 8;
                } else if (c_str_cmp(node.r, "fn")) {
                    mult = 8;
                } else if (c_str_cmp(node.r, "real")) {
                    mult = 16;
                }
                size = (mult * op);
                if (size > 0) {
                    stack_size += size;
                    w.print(".equ {s}, -{d}\n", .{ std.mem.span(node.l), stack_size }) catch continue;
                } else {
                    arg_spill_size += size;
                    w.print(".equ {s}, {d}\n", .{ std.mem.span(node.l), arg_spill_size }) catch continue;
                }
                w.flush() catch {
                    std.debug.print("Stack section flush failed \n", .{});
                };
                n = if (node.next) |next| next else null;
            }
        }
        return (((stack_size + 16) + 8 + 15) & ~@as(usize, 0xF)) - 8;
    }

    fn emit_static(self: *Emitter, s: ?*c.struct_tac_stack, w: *std.Io.Writer) void {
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

    fn emit_func(self: *Emitter, f: ?*c.struct_tac_func, w: *std.Io.Writer) void {
        if (f) |func| {
            std.debug.print("mips emitting {s}\n", .{func.name});
            var stack_size: usize = 0;
            if (c_str_cmp(func.name, "global")) {
                _ = w.write("\n\t.globl _start\n\t.section .data\n") catch return;
                self.emit_static(func.stack, w);
                _ = w.write("\n\t.section .text\n") catch return;
            } else {
                stack_size = self.emit_stack(func.stack, w);
                w.print("\n{s}:\n", .{std.mem.span(func.name)}) catch return;
                w.print("\taddi sp, sp, -{d}\n", .{stack_size}) catch return;
                w.print("\tsd ra, {d}(sp)\n", .{stack_size - 8}) catch return;
                w.print("\tsd s0, {d}(sp)\n", .{stack_size - 16}) catch return;
                w.print("\tmv s0, sp\n", .{}) catch return;
                self.emit_tacs(func.stms, func.stack, w);
                if (c_str_cmp(func.name, "_start")) {
                    _ = w.write("\tli a7, 93\n") catch return;
                    // _ = w.write("\tli a0, 0\n") catch return;
                    _ = w.write("\tecall\n") catch return;
                } else {
                    _ = w.write("\tld ra, 8(s0)\n") catch return;
                    _ = w.write("\tld s0, 0(s0)\n") catch return;
                    _ = w.write("\taddi sp, sp, 16\n") catch return;
                    _ = w.write("\tret\n\n") catch return;
                }
            }
            w.flush() catch {};
            self.emit_func(func.next, w);
        }

        return;
    }
};

export fn mips_emit(fname: [*:0]const u8, tf: ?*c.struct_tac_func) c_int {
    std.debug.print("Compiling to {s}\n", .{fname});

    const emitter = Emitter.init(fname, tf);

    if (emitter) |e| {
        defer e.deinit();
        var w: *std.Io.Writer = &e.obj_file.interface;
        defer w.flush() catch {};
        e.backpatch(tf, tf) catch |err| {
            std.debug.print("Backpatch failed: {any}\n", .{err});
            return 1;
        };
        e.emit_func(tf, w);
        std.debug.print("Emitter success\n", .{});
        return 0;
    }

    std.debug.print("Emitter failed to init\n", .{});
    return 1;
}
