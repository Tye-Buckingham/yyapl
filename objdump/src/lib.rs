use std::convert::TryInto;
use std::ffi::CStr;
use std::fmt;
use std::fs::File;
use std::io::prelude::*;
use std::os::raw::c_char;
use std::os::unix::ffi::OsStrExt;
use std::path::Path;

enum EntryType {
    Offset,
    Reference,
    Symbol,
    Record,
}

impl fmt::Display for EntryType {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        match self {
            EntryType::Offset => write!(f, "Offset"),
            EntryType::Reference => write!(f, "Reference"),
            EntryType::Symbol => write!(f, "Symbol"),
            EntryType::Record => write!(f, "Record"),
        }
    }
}

struct Entry {
    e_type: EntryType,
    scope: i32,
    name: String,
}

impl fmt::Display for Entry {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        write!(f, "Entry: {} is of type {}", self.name, self.e_type)
    }
}

enum Section {
    Text,
    Data,
    RoData,
}

impl fmt::Display for Section {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        match self {
            Section::Text => write!(f, "Text"),
            Section::Data => write!(f, "Data"),
            Section::RoData => write!(f, "RoData"),
        }
    }
}

struct Symbol {
    entry: Entry,
    section: Section,
    location: u32,
}

impl fmt::Display for Symbol {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        write!(
            f,
            "{}\nSymbol: {} @ {}",
            self.entry, self.location, self.section
        )
    }
}

impl Symbol {
    fn disk_size(&self) -> usize {
        4 + 4 + 2 + self.entry.name.len()
    }
}

enum RelocType {
    RX86_64Pc32,
}

impl fmt::Display for RelocType {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        match self {
            RelocType::RX86_64Pc32 => write!(f, "x86_64 PC 32"),
        }
    }
}

enum DataValue {
    Real(f64),
    Integer(i64),
}

struct DataSeg {
    size: u64,
    value: DataValue,
}

impl fmt::Display for DataSeg {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        match &self.value {
            DataValue::Real(v) => write!(f, "Data Seg: size {}, Real {}", self.size, v),
            DataValue::Integer(v) => write!(f, "Data Seg: size {}, Integer {}", self.size, v),
        }
    }
}

struct RelocInfo {
    entry: Entry,
    section: Section,
    offset: u8,
    rl_type: RelocType,
    ds: DataSeg,
}

impl RelocInfo {
    fn disk_size(&self) -> usize {
        4 + 1 + 4 + 8 + 4 + 8 + 2 + self.entry.name.len()
    }
}

impl fmt::Display for RelocInfo {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        write!(
            f,
            "{}\n{}\nReloc Info: {}, {} {}",
            self.entry, self.section, self.offset, self.rl_type, self.ds
        )
    }
}

// define obj struct
struct Object {
    text_sz: usize,
    data_sz: usize,
    sym_sz: usize,
    reloc_sz: usize,
    text: Vec<u8>,
    data: Vec<u8>,
    syms: Vec<Symbol>,
    num_syms: usize,
    reloc: Vec<RelocInfo>,
    num_reloc: usize,
}

impl fmt::Display for Object {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        write!(
            f,
            "Object: t_sz {}, d_sz {}, s_sz {}, rl_sz {}",
            self.text_sz, self.data_sz, self.sym_sz, self.reloc_sz
        )?;

        for t in &self.text {
            write!(f, "{}", t)?;
        }
        write!(f, "\n")?;

        for d in &self.data {
            write!(f, "{}", d)?;
        }
        write!(f, "\n")?;

        for s in &self.syms {
            write!(f, "{}", s)?;
        }
        write!(f, "\n")?;

        for r in &self.reloc {
            write!(f, "{}", r)?;
        }

        Ok(())
    }
}

fn read_sz(fp: &mut File) -> Result<usize, usize> {
    let mut sz_buf = [0u8; std::mem::size_of::<usize>()];
    let mut res: usize = usize::MAX;

    match fp.read_exact(&mut sz_buf) {
        Ok(ok) => ok,
        Err(error) => {
            println!("Error reading test sz:\n{error}");
            return Err(res);
        }
    }
    if sz_buf.len() == 8 {
        res = usize::from_ne_bytes(sz_buf)
    } else {
        let mut tmp = [0u8; 8];
        tmp[..4].copy_from_slice(&sz_buf);
        res = usize::from_ne_bytes(sz_buf)
    };

    Ok(res)
}

fn read_sym(fp: &mut File) -> Result<Symbol, Symbol> {
    let mut res: Symbol = Symbol {
        entry: Entry {
            e_type: EntryType::Symbol,
            scope: 0,
            name: "".to_string(),
        },
        section: Section::Text,
        location: 0,
    };
    let mut name_len_buf = [0u8; 2];
    match fp.read_exact(&mut name_len_buf) {
        Ok(ok) => ok,
        Err(error) => {
            println!("Error reading symbol size:\n{error}");
            return Err(res);
        }
    }
    let name_len: u16 = u16::from_ne_bytes(name_len_buf);
    let mut name_buf = vec![0u8; name_len as usize];
    match fp.read_exact(&mut name_buf) {
        Ok(ok) => ok,
        Err(error) => {
            println!("Error reading symbol name:\n{error}");
            return Err(res);
        }
    }

    res.entry.name = match String::from_utf8(name_buf) {
        Ok(s) => s,
        Err(error) => {
            println!("invalid UTF-8:\n{error}");
            return Err(res);
        }
    };

    let mut section_buf = [0u8; 4];
    match fp.read_exact(&mut section_buf) {
        Ok(ok) => ok,
        Err(error) => {
            println!("Error reading symbol section:\n{error}");
            return Err(res);
        }
    }

    res.section = match u32::from_ne_bytes(section_buf) {
        0 => Section::Text,
        1 => Section::Data,
        2 => Section::RoData,
        _ => {
            println!(
                "Unknown Section type {} of symbol {}",
                u32::from_ne_bytes(section_buf),
                res.entry.name
            );
            return Err(res);
        }
    };

    let mut location_buf = [0u8; 4];
    match fp.read_exact(&mut location_buf) {
        Ok(ok) => ok,
        Err(error) => {
            println!("Error reading symbol location:\n{error}");
            return Err(res);
        }
    }
    res.location = u32::from_ne_bytes(location_buf);
    println!("Found sym {}", res.entry.name);
    Ok(res)
}

fn read_reloc(fp: &mut File) -> Result<RelocInfo, RelocInfo> {
    let mut res: RelocInfo = RelocInfo {
        entry: Entry {
            e_type: EntryType::Reference,
            scope: 0,
            name: "".to_string(),
        },
        section: Section::Text,
        offset: 0,
        rl_type: RelocType::RX86_64Pc32,
        ds: DataSeg {
            size: 0,
            value: DataValue::Integer(0),
        },
    };
    let mut name_len_buf = [0u8; 2];
    match fp.read_exact(&mut name_len_buf) {
        Ok(ok) => ok,
        Err(error) => {
            println!("Error reading reloc size:\n{error}");
            return Err(res);
        }
    }
    let name_len: u16 = u16::from_ne_bytes(name_len_buf);
    let mut name_buf = vec![0u8; name_len as usize];
    match fp.read_exact(&mut name_buf) {
        Ok(ok) => ok,
        Err(error) => {
            println!("Error reading reloc name:\n{error}");
            return Err(res);
        }
    }

    res.entry.name = match String::from_utf8(name_buf) {
        Ok(s) => s,
        Err(error) => {
            println!("invalid UTF-8:\n{error}");
            return Err(res);
        }
    };

    // section + offset + type + ds.size + ds.type + ds.val
    let mut buf = [0u8; 4 + 1 + 4 + 8 + 4 + 8];
    match fp.read_exact(&mut buf) {
        Ok(ok) => ok,
        Err(error) => {
            println!("Error reading symbol:\n{error}");
            return Err(res);
        }
    }

    res.section = match u32::from_ne_bytes(buf[0..4].try_into().unwrap()) {
        0 => Section::Text,
        1 => Section::Data,
        2 => Section::RoData,
        _ => {
            println!(
                "Unknown Section type {} of symbol {}",
                u32::from_ne_bytes(buf[0..4].try_into().unwrap()),
                res.entry.name
            );
            return Err(res);
        }
    };

    res.offset = u8::from_ne_bytes(buf[4..5].try_into().unwrap());

    res.rl_type = match u32::from_ne_bytes(buf[5..9].try_into().unwrap()) {
        0 => RelocType::RX86_64Pc32,
        _ => {
            println!(
                "Unknown reloc type {} of symbol {}",
                u32::from_ne_bytes(buf[5..9].try_into().unwrap()),
                res.entry.name
            );
            return Err(res);
        }
    };

    res.ds.size = u64::from_ne_bytes(buf[9..17].try_into().unwrap());
    res.ds.value = match u32::from_ne_bytes(buf[17..21].try_into().unwrap()) {
        0 => DataValue::Integer(i64::from_ne_bytes(buf[21..29].try_into().unwrap())),
        1 => DataValue::Real(f64::from_ne_bytes(buf[21..29].try_into().unwrap())),
        _ => {
            println!(
                "Unknown reloc type {} of symbol {}",
                u32::from_ne_bytes(buf[17..21].try_into().unwrap()),
                res.entry.name
            );
            return Err(res);
        }
    };

    println!("Found reloc {}", res.entry.name);
    Ok(res)
}

#[unsafe(no_mangle)]
pub extern "C" fn objdump(path: *const c_char) -> i32 {
    if path.is_null() {
        return -1;
    }

    let cstr = unsafe { CStr::from_ptr(path) };
    let bytes = cstr.to_bytes();
    let os_str = std::ffi::OsStr::from_bytes(bytes);
    let path = Path::new(os_str);

    let mut obj: Object = Object {
        text_sz: 0,
        data_sz: 0,
        sym_sz: 0,
        reloc_sz: 0,
        text: Vec::<u8>::new(),
        data: Vec::<u8>::new(),
        syms: Vec::<Symbol>::new(),
        num_syms: 0,
        reloc: Vec::<RelocInfo>::new(),
        num_reloc: 0,
    };

    let mut fp = match File::open(path) {
        Ok(file) => file,
        Err(error) => {
            println!("Error opening file {}:\n{error}", path.display());
            return -1;
        }
    };

    obj.sym_sz = match read_sz(&mut fp) {
        Ok(sz) => sz,
        Err(_error) => {
            println!("Error reading symbol size");
            return -1;
        }
    };
    obj.reloc_sz = match read_sz(&mut fp) {
        Ok(sz) => sz,
        Err(_error) => {
            println!("Error reading relocation size");
            return -1;
        }
    };
    obj.text_sz = match read_sz(&mut fp) {
        Ok(sz) => sz,
        Err(_error) => {
            println!("Error reading text size");
            return -1;
        }
    };
    obj.data_sz = match read_sz(&mut fp) {
        Ok(sz) => sz,
        Err(_error) => {
            println!("Error reading data size");
            return -1;
        }
    };

    println!("Symbol Size: {}", obj.sym_sz);
    println!("Reloc Size: {}", obj.reloc_sz);
    println!("Text Size: {}", obj.text_sz);
    println!("Data Size: {}", obj.data_sz);

    let mut count = 0;
    while count < obj.sym_sz {
        let sym = match read_sym(&mut fp) {
            Ok(ok) => ok,
            Err(error) => {
                println!("Error reading symbol!");
                return 1;
            }
        };
        count += sym.disk_size();
        obj.syms.push(sym);
    }

    count = 0;

    while count < obj.reloc_sz {
        let reloc = match read_reloc(&mut fp) {
            Ok(ok) => ok,
            Err(error) => {
                println!("Error reading symbol!");
                return 1;
            }
        };
        count += reloc.disk_size();
        obj.reloc.push(reloc);
    }

    println!("{}", obj);

    0
}
