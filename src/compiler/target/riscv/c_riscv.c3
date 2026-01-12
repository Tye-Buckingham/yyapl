module c_riscv;

import std::io;

struct MemMap {
	char* sym;
	char* mem;
	MemMap* next;
}

struct MemLoc {
	char* mapped_sym;
	char* mem_loc;
	MemLoc* next;
}

struct Tac {
	char* l;
	char* op;
	char* r;
	Tac* next;
}

struct TacStack {
	Tac* declares;
}

struct TacFunc {
	char* name;
	TacStack* stack;
	Tac* stms;
	MemMap* mp;
	MemLoc* ml;
	TacFunc* next;
}

extern fn char* mm_get_mapped_sym(MemMap* mp, char* mem);

File? obj_file;

fn int riscv_emit(ZString fname, TacFunc* tf) @export ("riscv_emit")
{

  obj_file = file::open(fname.str_view(), "w");
  io::printfn("compiling to %s", fname);

  usz? writ = io::fprintf(&obj_file, "\t.file 1 \"%s\"\n", fname);
  if (catch excuse = writ)
  {
    io::printfn("Failed to write to file %s", fname);
    return 1;
  }

  if (catch excuse = obj_file.close()) {
    io::printfn("Failed to close file %s", fname);
    return 1;
  }

  return 0;
}
