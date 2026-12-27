{
  description = "yyapl — compiler with AMD64, RISC-V, and ARM backends";

  inputs = {
    nixpkgs.url     = "github:NixOS/nixpkgs/nixos-unstable";
    flake-utils.url = "github:numtide/flake-utils";
  };

  outputs = { self, nixpkgs, flake-utils }:
    flake-utils.lib.eachDefaultSystem (system:
      let
        pkgs = nixpkgs.legacyPackages.${system};

        yyapl = pkgs.gcc14Stdenv.mkDerivation {
          pname   = "yyapl";
          version = "0.1.0";
          src     = ./.;

          nativeBuildInputs = with pkgs; [
            flex
            bison
            rustc   # ARM backend (c_arm.rs) + objdump staticlib
            zig     # RISC-V backend (c_riscv.zig)
          ];

          # Override the hardcoded CC := gcc-14 in the Makefile;
          # gcc14Stdenv exposes gcc14 as plain `gcc` in PATH.
          makeFlags = [ "CC=gcc" ];

          # The Makefile builds with -O0 for debugging; _FORTIFY_SOURCE
          # (added by Nix hardening) needs optimisation and warns otherwise.
          hardeningDisable = [ "fortify" ];

          preBuild = ''
            # --- objdump staticlib ---
            # No external cargo deps, build directly with rustc.
            mkdir -p objdump/target/release objdump/include

            rustc --crate-type staticlib objdump/src/lib.rs \
              -O -o objdump/target/release/libobjdump.a

            # Generate the C header for the single exported symbol.
            cat > objdump/include/objdump.h << 'HEADER'
#ifndef OBJDUMP_H
#define OBJDUMP_H
int objdump(const char *path);
#endif /* OBJDUMP_H */
HEADER

            # Zig requires a writable cache dir (sandbox has no $HOME).
            export ZIG_GLOBAL_CACHE_DIR=$(mktemp -d)
            export ZIG_LOCAL_CACHE_DIR=$(mktemp -d)

            # Output directory expected by the Makefile.
            mkdir -p src/build out
          '';

          buildPhase = ''
            runHook preBuild
            make yyapl CC=gcc
            runHook postBuild
          '';

          installPhase = ''
            runHook preInstall
            mkdir -p $out/bin
            cp yyapl $out/bin/
            runHook postInstall
          '';

          meta = {
            description = "yyapl compiler";
            platforms   = pkgs.lib.platforms.linux;
          };
        };

      in {
        packages.default = yyapl;

        # `nix develop` shell with everything needed for development and testing.
        devShells.default = pkgs.gcc14Stdenv.mkDerivation {
          name = "yyapl-dev";

          hardeningDisable = [ "fortify" ];

          nativeBuildInputs = with pkgs; [
            flex
            bison
            rustc
            cargo   # needed for `cargo clean` and iterative dev
            zig
            # Linting
            rustfmt
            shellcheck
            # Testing
            valgrind
            lcov
            # RISC-V target (run compiled output)
            pkgsCross.riscv64-embedded.buildPackages.binutils
            qemu
          ];

          shellHook = ''
            export GCOV=${pkgs.gcc14Stdenv.cc.cc}/bin/gcov
            export UNITY_DIR=${pkgs.unity-test.src}/src
            export RISCV_PREFIX=${pkgs.pkgsCross.riscv64-embedded.stdenv.targetPlatform.config}-
            export ZIG_GLOBAL_CACHE_DIR="$PWD/.zig-cache"
            mkdir -p .zig-cache out
            echo "yyapl dev shell ready"
            echo "  make yyapl                     — build"
            echo "  make test_runner               — tests + coverage"
            echo "  make BACKEND=riscv benchmark_runner — benchmarks"
            echo "  make lint                      — format and lint checks"
          '';
        };
      }
    );
}
