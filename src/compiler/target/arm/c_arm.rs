use std::ffi::CStr;
use std::fmt;
use std::fs::File;
use std::io::prelude::*;
use std::os::raw::c_char;
use std::os::unix::ffi::OsStrExt;
use std::path::Path;

const TEMP_REGS: [&str; 1] = ["1", "2", "3"];

#[repr(C)]
struct MemMap {
    sym: *mut c_char,
    mem: *mut c_char,
    next: *mut MemMap,
}

#[repr(C)]
struct MemLoc {
    mapped_sym: *mut c_char,
    mem_loc: *mut c_char,
    next: *mut MemLoc,
}

#[repr(C)]
struct Tac {
    l: *mut c_char,
    op: *mut c_char,
    r: *mut c_char,
    next: *mut Tac,
}

#[repr(C)]
struct TacStack {
    declares: *mut Tac,
}

#[repr(C)]
struct TacFunc {
    name: *mut c_char,
    stack: *mut TacStack,
    stms: *mut Tac,
    mp: *mut MemMap,
    ml: *mut MemLoc,
    next: *mut TacFunc,
}

struct Object<'a> {
    funcs: *mut TacFunc,
    path: &'a Path,
    fp: File,
}

#[unsafe(no_mangle)]
pub extern "C" fn arm_emit(fname: *const c_char, tf: *mut TacFunc) -> i32 {
    if fname.is_null() {
        return -1;
    }

    let cstr = unsafe { CStr::from_ptr(fname) };
    let bytes = cstr.to_bytes();
    let os_str = std::ffi::OsStr::from_bytes(bytes);
    let path = Path::new(os_str);
    let mut fp = match File::open(path) {
        Ok(file) => file,
        Err(error) => {
            println!("Error opening file {}:\n{error}", path.display());
            return 1;
        }
    };
    let mut obj: Object = Object {
        funcs: tf,
        path: path,
        fp: fp,
    };
    println!("Compiling to {}", obj.path.display());
    0
}
