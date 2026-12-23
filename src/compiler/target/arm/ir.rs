// TODO: remove once emit.rs consumes the IR.
#![allow(dead_code)]

use std::path::Path;

pub struct CompileUnit<'a> {
    /// The `.s` file to write.
    pub out_path: &'a Path,
    pub funcs: Vec<Func<'a>>,
}

pub struct Func<'a> {
    pub name: &'a str,
    pub declares: Vec<Tac<'a>>,
    pub stms: Vec<Tac<'a>>,
    pub mem_map: Vec<MemMap<'a>>,
    pub mem_locs: Vec<MemLoc<'a>>,
}

pub struct Tac<'a> {
    /// `l`/`r` are NULL for some ops, should be calloc'd
    pub l: Option<&'a str>,
    /// 'op' is always set
    pub op: &'a str,
    pub r: Option<&'a str>,
}

pub struct MemMap<'a> {
    pub sym: &'a str,
    pub mem: &'a str,
}

pub struct MemLoc<'a> {
    pub mapped_sym: &'a str,
    pub mem_loc: &'a str,
}
