//! Small helpers shared by every stage of the RISC-V backend.
const std = @import("std");

pub fn atoi(str: []const u8) isize {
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

pub fn c_str_cmp(c_str: [*:0]const u8, cmp: []const u8) bool {
    return std.mem.eql(u8, std.mem.span(c_str), cmp);
}
