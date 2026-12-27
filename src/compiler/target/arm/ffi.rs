use std::ffi::{CStr, OsStr, c_char};
use std::fmt;
use std::os::unix::ffi::OsStrExt;
use std::path::Path;

use crate::ir;

#[repr(C)]
pub struct MemMap {
    pub(crate) sym: *const c_char,
    pub(crate) mem: *const c_char,
    pub(crate) next: *const MemMap,
}

#[repr(C)]
pub struct MemLoc {
    pub(crate) mapped_sym: *const c_char,
    pub(crate) mem_loc: *const c_char,
    pub(crate) next: *const MemLoc,
}

#[repr(C)]
pub struct Tac {
    pub(crate) l: *const c_char,
    pub(crate) op: *const c_char,
    pub(crate) r: *const c_char,
    pub(crate) next: *const Tac,
}

#[repr(C)]
pub struct TacStack {
    pub(crate) declares: *const Tac,
}

#[repr(C)]
pub struct TacFunc {
    pub(crate) name: *const c_char,
    pub(crate) stack: *const TacStack,
    pub(crate) stms: *const Tac,
    pub(crate) mp: *const MemMap,
    pub(crate) ml: *const MemLoc,
    pub(crate) next: *const TacFunc,
}

/// Why the C input was rejected. `&'static str` names the offending field.
#[derive(Debug, PartialEq, Eq)]
pub enum FfiError {
    Null(&'static str),
    Utf8(&'static str),
}

impl fmt::Display for FfiError {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        match self {
            FfiError::Null(field) => write!(f, "unexpected NULL in `{field}`"),
            FfiError::Utf8(field) => write!(f, "`{field}` is not valid UTF-8"),
        }
    }
}

pub unsafe fn with_compile_unit<R>(
    fname: *const c_char,
    tf: *const TacFunc,
    f: impl for<'a> FnOnce(&ir::CompileUnit<'a>) -> R,
) -> Result<R, FfiError> {
    let unit = unsafe { convert(fname, tf) }?;
    Ok(f(&unit))
}

unsafe fn convert<'a>(
    fname: *const c_char,
    tf: *const TacFunc,
) -> Result<ir::CompileUnit<'a>, FfiError> {
    let fname = unsafe { nonnull_cstr(fname, "fname") }?;
    Ok(ir::CompileUnit {
        out_path: Path::new(OsStr::from_bytes(fname.to_bytes())),
        funcs: unsafe { list(tf, |f| f.next, |f| func(f)) }?,
    })
}

unsafe fn func<'a>(f: &TacFunc) -> Result<ir::Func<'a>, FfiError> {
    unsafe {
        Ok(ir::Func {
            name: required_str(f.name, "tac_func.name")?,
            // `stack` itself may be NULL
            declares: match f.stack.as_ref() {
                Some(s) => list(s.declares, |t| t.next, |t| tac(t))?,
                None => Vec::new(),
            },
            stms: list(f.stms, |t| t.next, |t| tac(t))?,
            mem_map: list(
                f.mp,
                |m| m.next,
                |m| {
                    Ok(ir::MemMap {
                        sym: required_str(m.sym, "mem_map.sym")?,
                        mem: required_str(m.mem, "mem_map.mem")?,
                    })
                },
            )?,
            mem_locs: list(
                f.ml,
                |m| m.next,
                |m| {
                    Ok(ir::MemLoc {
                        mapped_sym: required_str(m.mapped_sym, "mem_loc.mapped_sym")?,
                        mem_loc: required_str(m.mem_loc, "mem_loc.mem_loc")?,
                    })
                },
            )?,
        })
    }
}

unsafe fn tac<'a>(t: &Tac) -> Result<ir::Tac<'a>, FfiError> {
    unsafe {
        Ok(ir::Tac {
            l: optional_str(t.l, "tac.l")?,
            op: required_str(t.op, "tac.op")?,
            r: optional_str(t.r, "tac.r")?,
        })
    }
}

unsafe fn list<'a, T: 'a, U>(
    mut head: *const T,
    next: impl Fn(&'a T) -> *const T,
    mut conv: impl FnMut(&'a T) -> Result<U, FfiError>,
) -> Result<Vec<U>, FfiError> {
    let mut out = Vec::new();
    while let Some(node) = unsafe { head.as_ref() } {
        out.push(conv(node)?);
        head = next(node);
    }
    Ok(out)
}

unsafe fn nonnull_cstr<'a>(p: *const c_char, field: &'static str) -> Result<&'a CStr, FfiError> {
    if p.is_null() {
        return Err(FfiError::Null(field));
    }
    Ok(unsafe { CStr::from_ptr(p) })
}

unsafe fn required_str<'a>(p: *const c_char, field: &'static str) -> Result<&'a str, FfiError> {
    unsafe { nonnull_cstr(p, field) }?
        .to_str()
        .map_err(|_| FfiError::Utf8(field))
}

unsafe fn optional_str<'a>(
    p: *const c_char,
    field: &'static str,
) -> Result<Option<&'a str>, FfiError> {
    if p.is_null() {
        return Ok(None);
    }
    unsafe { required_str(p, field) }.map(Some)
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::ffi::CString;
    use std::ptr::null;

    fn s(v: &str) -> CString {
        CString::new(v).unwrap()
    }

    #[test]
    fn converts_full_func_list() {
        let (name0, name1) = (s("global"), s("main"));
        let (l, op, r) = (s("x"), s("="), s("1"));
        let (sym, mem) = (s("x"), s("[sp, #8]"));
        let (msym, mloc) = (s("x"), s("-8"));

        let stm = Tac {
            l: l.as_ptr(),
            op: op.as_ptr(),
            r: r.as_ptr(),
            next: null(),
        };
        let decl = Tac {
            l: null(),
            op: op.as_ptr(),
            r: null(),
            next: null(),
        };
        let stack = TacStack { declares: &decl };
        let mp = MemMap {
            sym: sym.as_ptr(),
            mem: mem.as_ptr(),
            next: null(),
        };
        let ml = MemLoc {
            mapped_sym: msym.as_ptr(),
            mem_loc: mloc.as_ptr(),
            next: null(),
        };

        let f1 = TacFunc {
            name: name1.as_ptr(),
            stack: &stack,
            stms: &stm,
            mp: &mp,
            ml: &ml,
            next: null(),
        };
        let f0 = TacFunc {
            name: name0.as_ptr(),
            stack: null(),
            stms: null(),
            mp: null(),
            ml: null(),
            next: &f1,
        };
        let out = s("out/a.s");

        let got = unsafe {
            with_compile_unit(out.as_ptr(), &f0, |i| {
                assert_eq!(i.out_path, Path::new("out/a.s"));
                assert_eq!(i.funcs.len(), 2);
                assert_eq!(i.funcs[0].name, "global");
                assert!(i.funcs[0].declares.is_empty());

                let m = &i.funcs[1];
                assert_eq!(m.name, "main");
                assert_eq!(
                    (m.stms[0].l, m.stms[0].op, m.stms[0].r),
                    (Some("x"), "=", Some("1"))
                );
                assert_eq!((m.declares[0].l, m.declares[0].r), (None, None));
                assert_eq!((m.mem_map[0].sym, m.mem_map[0].mem), ("x", "[sp, #8]"));
                assert_eq!(
                    (m.mem_locs[0].mapped_sym, m.mem_locs[0].mem_loc),
                    ("x", "-8")
                );
                42
            })
        };
        assert_eq!(got, Ok(42));
    }

    #[test]
    fn null_head_is_empty() {
        let out = s("a.s");
        let n = unsafe { with_compile_unit(out.as_ptr(), null(), |i| i.funcs.len()) };
        assert_eq!(n, Ok(0));
    }

    #[test]
    fn null_fname_rejected() {
        let r = unsafe { with_compile_unit(null(), null(), |_| ()) };
        assert_eq!(r, Err(FfiError::Null("fname")));
    }

    #[test]
    fn null_required_field_rejected() {
        let (out, name) = (s("a.s"), s("f"));
        let bad = Tac {
            l: null(),
            op: null(),
            r: null(),
            next: null(),
        };
        let f = TacFunc {
            name: name.as_ptr(),
            stack: null(),
            stms: &bad,
            mp: null(),
            ml: null(),
            next: null(),
        };
        let r = unsafe { with_compile_unit(out.as_ptr(), &f, |_| ()) };
        assert_eq!(r, Err(FfiError::Null("tac.op")));
    }

    #[test]
    fn invalid_utf8_rejected() {
        let out = s("a.s");
        let name = CString::new(vec![0xffu8, 0xfe]).unwrap();
        let f = TacFunc {
            name: name.as_ptr(),
            stack: null(),
            stms: null(),
            mp: null(),
            ml: null(),
            next: null(),
        };
        let r = unsafe { with_compile_unit(out.as_ptr(), &f, |_| ()) };
        assert_eq!(r, Err(FfiError::Utf8("tac_func.name")));
    }
}
