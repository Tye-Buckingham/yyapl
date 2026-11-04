const std = @import("std");

// generated from tac.h by `zig translate-c` (see Makefile), @cImport was removed in zig 0.17
const c = @import("c");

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

const RegKind = enum { REG_BYTE, REG_INT, REG_REAL, REG_FN, NOT_REG };
const HS = enum { R, L, B, N };

const Emitter = struct {
    fp_thread: *std.Io.Threaded,
    obj_file: std.Io.File.Writer,
    fp: std.Io.File,
    io: std.Io,
    tf: ?*c.struct_tac_func,
    buf: []u8,
    loop_n: usize,

    fn atoi(str: []const u8) isize {
        var i: usize = 0;

        while (i < str.len and std.ascii.isWhitespace(str[i])) : (i += 1) {}

        var sign: isize = 1;
        if (i < str.len and str[i] == '+') {
            i += 1;
        } else if (i < str.len and str[i] == '-') {
            sign = -1;
            i += 1;
        }

        var val: isize = 0;
        var found_digit = false;

        while (i < str.len and std.ascii.isDigit(str[i])) : (i += 1) {
            found_digit = true;
            val = val * 10 + (str[i] - '0');
        }

        if (!found_digit) {
            std.debug.print("Couldn't atoi {s}\n", .{str});
            return 0;
        }
        return sign * val;
    }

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
        const num: usize = @intCast(Emitter.atoi(n));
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

    fn get_arg_register(allocator: std.mem.Allocator, n: []const u8, rk: RegKind) ![]const u8 {
        const num: usize = @intCast(Emitter.atoi(n));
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

    fn get_param_register(allocator: std.mem.Allocator, n: []const u8, rk: RegKind) ![]const u8 {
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
        return Emitter.get_ret_register(allocator, rk);
    }

    fn is_reg(operand: []const u8) bool {
        for (all_regs) |r| {
            if (std.mem.eql(u8, operand, r)) {
                return true;
            }
        }
        return false;
    }

    fn is_imm(operand: []const u8) bool {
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

    fn get_matching_scratch(allocator: std.mem.Allocator, reg: []const u8, hs: HS) ![]const u8 {
        if (Emitter.is_reg(reg) and reg[0] == 'f') {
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
        const lhs_is_reg = Emitter.is_reg(std.mem.span(t.l));
        const rhs_is_reg = Emitter.is_reg(std.mem.span(t.r));
        const rhs_is_imm = Emitter.is_imm(std.mem.span(t.r));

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
        const scr_reg = try Emitter.get_matching_scratch(allocator, std.mem.span(t.r), side);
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

        const num = Emitter.atoi(input[i..]);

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
            reg_offset = try self.convert_reg(c_alloc, temp, tac_func);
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
            ret = try get_ret_register(c_alloc, rk);
        } else if (std.mem.indexOf(u8, cmp, exit_slice)) |_| {
            ret = try get_exit_register(c_alloc, rk);
        } else if (std.mem.indexOf(u8, cmp, "(%ar")) |idx| {
            const arg_reg = try get_arg_register(c_alloc, cmp[idx + 3 ..], rk);
            if (mem_offset >= 0) {
                ret = try std.fmt.allocPrint(c_alloc, "{d}({s})", .{ mem_offset, arg_reg });
            } else {
                ret = try std.fmt.allocPrint(c_alloc, "({s}, {s}, {d})", .{ arg_reg, reg_offset, mult });
            }
        } else if (std.mem.indexOf(u8, cmp, "%ar")) |idx| {
            ret = try get_arg_register(c_alloc, cmp[idx + 3 ..], rk);
        } else if (std.mem.indexOf(u8, cmp, "%pr")) |idx| {
            ret = try get_param_register(c_alloc, cmp[idx + 3 ..], rk);
        } else if (std.mem.indexOf(u8, cmp, "%tr")) |idx| {
            ret = try get_temp_register(c_alloc, cmp[idx + 3 ..], rk);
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
                tac.l = try c_alloc.dupeSentinel(u8, new_l, 0);

                var new_r = try self.convert_reg(c_alloc, std.mem.span(tac.r), lowest);
                if (c_str_cmp(tac.r, new_r)) {
                    c_alloc.free(new_r);
                    new_r = try self.convert_reg(c_alloc, std.mem.span(tac.r), global);
                }
                std.c.free(tac.r);
                tac.r = try c_alloc.dupeSentinel(u8, new_r, 0);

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
                if (std.mem.indexOf(u8, std.mem.span(current.l), "%spill")) |_| {
                    const spill: *c.struct_spill = try allocator.create(c.struct_spill);
                    spill.spill = try allocator.dupeSentinel(u8, std.mem.span(current.l)[1..], 0);
                    spill.pos = -1;
                    spill.next = null;
                    c.stack_append_spill(tf, spill, "(sp)");
                    std.c.free(current.l);
                    current.l = try allocator.dupeSentinel(u8, std.mem.span(spill.spill), 0);
                    c.spill_free(spill);
                }

                if (std.mem.indexOf(u8, std.mem.span(current.r), "%spill")) |_| {
                    const spill: *c.struct_spill = try allocator.create(c.struct_spill);
                    spill.spill = try allocator.dupeSentinel(u8, std.mem.span(current.r)[1..], 0);
                    spill.pos = -1;
                    spill.next = null;
                    c.stack_append_spill(tf, spill, "(sp)");
                    std.c.free(current.r);
                    current.r = try allocator.dupeSentinel(u8, std.mem.span(spill.spill), 0);
                    c.spill_free(spill);
                }
                var mvs: u8 = 0;
                const current_lhs: []const u8 = try allocator.dupe(u8, std.mem.span(current.l));
                defer allocator.free(current_lhs);
                while (needs_scratch(current)) |hs| {
                    const mv = try Emitter.get_scratch_move(allocator, current, hs);

                    if (prev) |p| {
                        p.next = mv;
                    }
                    mv.next = curr;

                    prev = mv;
                    mvs += 1;
                }
                // if both ops are mem then store back last lhs reg
                if (mvs == 2 and Emitter.needs_accumulator(std.mem.span(current.op))) {
                    const mv = try Emitter.get_post_scratch_save(allocator, current_lhs, std.mem.span(current.l));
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
            try self.backpatch(tac_func.next, global);
        }
    }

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
            o = Emitter.trim(operand[0..lparen]);
        }

        const inner = operand[lparen + 1 .. operand.len - 1];

        var it = std.mem.splitScalar(u8, inner, ',');

        const b = Emitter.trim(it.next() orelse return null);
        const i = Emitter.trim(it.next() orelse return null);
        const s = Emitter.trim(it.next() orelse return null);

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
        if (Emitter.parse_bis(std.mem.span(t.r))) |bis| {
            const scale = try std.fmt.parseInt(usize, bis.s, 10);
            const scratch = try Emitter.get_matching_scratch(allocator, std.mem.span(t.r), HS.R);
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

        if (Emitter.parse_bis(std.mem.span(t.l))) |bis| {
            const scale = try std.fmt.parseInt(usize, bis.s, 10);
            const scratch = try Emitter.get_matching_scratch(allocator, std.mem.span(t.l), HS.L);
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
        const is_l_reg = Emitter.is_reg(std.mem.span(tac.l));
        const is_r_reg = Emitter.is_reg(std.mem.span(tac.r));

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
            const scratch = try Emitter.get_matching_scratch(allocator, std.mem.span(tac.r), HS.R);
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
            const scratch = try Emitter.get_matching_scratch(allocator, std.mem.span(tac.r), HS.R);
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

    fn emit_tacs(self: *Emitter, t: ?*c.struct_tac, ts: ?*c.struct_tac_stack, w: *std.Io.Writer) !void {
        const allocator = std.heap.c_allocator;
        if (t) |tac| {
            // w.print("# {s} {s}, {s}\n", .{ std.mem.span(tac.op), std.mem.span(tac.l), std.mem.span(tac.r) }) catch return;
            Emitter.insert_bis_expansion(std.heap.c_allocator, tac, w) catch {};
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
                try Emitter.emit_assignment(tac, w);
            } else if (c_str_cmp(tac.op, "=&")) {
                if (!Emitter.is_reg(std.mem.span(tac.l))) {
                    const scratch = try Emitter.get_matching_scratch(allocator, std.mem.span(tac.r), HS.R);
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
            } else if (c_str_cmp(tac.op, "+")) {
                if (Emitter.is_imm(std.mem.span(tac.r))) {
                    w.print("\t{s} {s}, {s}, {s}\n", .{ "addi", std.mem.span(tac.l), std.mem.span(tac.l), std.mem.span(tac.r) }) catch return;
                } else {
                    w.print("\t{s} {s}, {s}, {s}\n", .{ "add", std.mem.span(tac.l), std.mem.span(tac.l), std.mem.span(tac.r) }) catch return;
                }
            } else if (c_str_cmp(tac.op, "-")) {
                if (Emitter.is_imm(std.mem.span(tac.r))) {
                    const val = std.fmt.parseInt(i64, std.mem.span(tac.r), 10) catch return;
                    if (val < 0) {
                        w.print("\t{s} {s}, {s}, {s}\n", .{ "addi", std.mem.span(tac.l), std.mem.span(tac.l), std.mem.span(tac.r) }) catch return;
                    } else {
                        w.print("\t{s} {s}, {s}, {s}\n", .{ "sub", std.mem.span(tac.l), std.mem.span(tac.l), std.mem.span(tac.r) }) catch return;
                    }
                } else {
                    w.print("\t{s} {s}, {s}, {s}\n", .{ "sub", std.mem.span(tac.l), std.mem.span(tac.l), std.mem.span(tac.r) }) catch return;
                }
            } else if (c_str_cmp(tac.op, "*")) {
                w.print("\t{s} {s}, {s}, {s}\n", .{ "mul", std.mem.span(tac.l), std.mem.span(tac.l), std.mem.span(tac.r) }) catch return;
            } else if (c_str_cmp(tac.op, "/")) {
                w.print("\t{s} {s}, {s}, {s}\n", .{ "div", std.mem.span(tac.l), std.mem.span(tac.l), std.mem.span(tac.r) }) catch return;
            } else if (c_str_cmp(tac.op, "call")) {
                if (c_str_cmp(tac.l, "__exit__")) {
                    _ = w.write("\tli a7, 93\n") catch return;
                    _ = w.write("\tecall\n") catch return;
                } else if (!c_str_cmp(tac.l, "__real2int__")) {
                    w.print("\t{s} {s}\n", .{ "jal", std.mem.span(tac.l) }) catch return;
                }
            } else if (c_str_cmp(tac.op, "calli")) {
                const scratch = try Emitter.get_matching_scratch(allocator, std.mem.span(tac.r), HS.R);
                defer allocator.free(scratch);
                if (!Emitter.is_reg(std.mem.span(tac.l))) {
                    w.print("\t{s} {s}, {s}\n", .{ "ld", scratch, std.mem.span(tac.l) }) catch return;
                    w.print("\t{s} ra, {s}, 0\n", .{ "jalr", scratch }) catch return;
                } else {
                    w.print("\t{s} ra, {s}, 0\n", .{ "jalr", std.mem.span(tac.l) }) catch return;
                }
            } else if (c_str_cmp(tac.op, "<<")) {
                if (Emitter.is_reg(std.mem.span(tac.r))) {
                    w.print("\t{s} {s}, {s}, {s}\n", .{ "sllw", std.mem.span(tac.l), std.mem.span(tac.l), std.mem.span(tac.r) }) catch return;
                } else {
                    w.print("\t{s} {s}, {s}, {s}\n", .{ "slliw", std.mem.span(tac.l), std.mem.span(tac.l), std.mem.span(tac.r) }) catch return;
                }
            } else if (c_str_cmp(tac.op, ">>")) {
                if (Emitter.is_reg(std.mem.span(tac.r))) {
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
            try self.emit_tacs(tac.next, ts, w);
        }
    }

    fn emit_stack(self: *Emitter, s: ?*c.struct_tac_stack, w: *std.Io.Writer) usize {
        _ = self;
        var stack_size: usize = 0;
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

    fn emit_func(self: *Emitter, f: ?*c.struct_tac_func, w: *std.Io.Writer) !void {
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
            try self.emit_func(func.next, w);
        }

        return;
    }
};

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
