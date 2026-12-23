mod emit;
mod ffi;
mod ir;

use std::fmt;
use std::io;
use std::os::raw::c_char;
use std::panic::{self, AssertUnwindSafe};

/// Return codes for C. `repr(i32)` makes this an `int` on the C side,
/// with exactly these values (see `c_arm.h`).
#[repr(i32)]
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Status {
    Ok = 0,
    EmitFailed = 1,
    BadInput = -1,
    Panic = -2,
}

/// Everything that can go wrong in `arm_emit`, as one type.
#[derive(Debug)]
enum ArmError {
    Input(ffi::FfiError),
    Emit(io::Error),
    Panic,
}

impl ArmError {
    fn status(&self) -> Status {
        match self {
            ArmError::Input(_) => Status::BadInput,
            ArmError::Emit(_) => Status::EmitFailed,
            ArmError::Panic => Status::Panic,
        }
    }
}

impl fmt::Display for ArmError {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        match self {
            ArmError::Input(e) => write!(f, "bad input from C: {e}"),
            ArmError::Emit(e) => write!(f, "{e}"),
            ArmError::Panic => write!(f, "internal error (panic)"),
        }
    }
}

fn try_emit(fname: *const c_char, tf: *const ffi::TacFunc) -> Result<(), ArmError> {
    panic::catch_unwind(AssertUnwindSafe(|| unsafe {
        ffi::with_compile_unit(fname, tf, emit::run)
    }))
    .map_err(|_| ArmError::Panic)? // did it panic?
    .map_err(ArmError::Input)? // was the C data valid?
    .map_err(ArmError::Emit) // did writing the output work?
}

#[unsafe(no_mangle)]
pub extern "C" fn arm_emit(fname: *const c_char, tf: *const ffi::TacFunc) -> Status {
    match try_emit(fname, tf) {
        Ok(()) => Status::Ok,
        Err(e) => {
            eprintln!("arm_emit: {e}");
            e.status()
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::ptr::null;

    #[test]
    fn null_fname_is_bad_input() {
        assert_eq!(arm_emit(null(), null()), Status::BadInput);
    }

    #[test]
    fn status_values_match_c_header() {
        assert_eq!(Status::Ok as i32, 0);
        assert_eq!(Status::EmitFailed as i32, 1);
        assert_eq!(Status::BadInput as i32, -1);
        assert_eq!(Status::Panic as i32, -2);
    }
}
