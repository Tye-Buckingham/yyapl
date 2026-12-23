use std::fs::File;
use std::io;
use std::path::Path;

use crate::ir;

#[allow(dead_code)]
const TEMP_REGS: [&str; 3] = ["1", "2", "3"];

#[allow(dead_code)]
struct Emitter<'a> {
    funcs: &'a [ir::Func<'a>],
    path: &'a Path,
    fp: File,
}

pub fn run(unit: &ir::CompileUnit) -> io::Result<()> {
    let fp = File::create(unit.out_path).map_err(|e| {
        io::Error::new(
            e.kind(),
            format!("error opening file {}: {e}", unit.out_path.display()),
        )
    })?;
    let emitter = Emitter {
        funcs: &unit.funcs,
        path: unit.out_path,
        fp,
    };
    println!("Compiling to {}", emitter.path.display());
    Ok(())
}
