"""Shared Ninja rules for optional Blood static-library packages."""

import os
import platform
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path


def blood_target() -> str:
    """Default Blood target triple for this host (override with BLOOD_TARGET)."""
    override = os.environ.get("BLOOD_TARGET")
    if override:
        return override
    machine = platform.machine().lower()
    if sys.platform == "darwin":
        arch = "arm64" if machine in ("arm64", "aarch64") else "x86_64"
        return f"{arch}-apple-macos15.0"
    if sys.platform.startswith("linux"):
        arch = "aarch64" if machine in ("arm64", "aarch64") else "x86_64"
        return f"{arch}-unknown-linux-gnu"
    return "arm64-apple-macos15.0"


def package_archive(n, *, name, package, output, target, rt_prefix, after=None, dependencies=()):
    """Declare one release Blood archive and all package-owned source inputs."""
    n.variable("blood", "blood")
    rule = f"blood_{name}_staticlib"
    n.rule(
        name=rule,
        command=f"$blood --version && $blood build {name} --emit staticlib --release "
                f"--target=$blood_target --rt-prefix=$blood_rt_prefix -o $out",
        description=f"BLOOD {name} $out",
        pool="console",
    )
    sources = [package / "package.blood",
               *sorted(path for folder in (package, *dependencies) for path in folder.glob("*.blood")
                       if path.is_file() and path != package / "package.blood"),
               Path("workspace.blood")]
    n.build(outputs=output, rule=rule, inputs=sources, implicit=[after] if after else None,
            variables={"blood_target": target, "blood_rt_prefix": rt_prefix})
    return output


def merge_static_archives(n, *, name, output, inputs):
    rule = f"{name}_blood_merge"
    n.rule(name=rule, command="$python tools/blood_build.py merge $out $in", description=f"{name} archive")
    n.build(outputs=output, rule=rule, inputs=inputs, implicit=[Path(__file__)])
    return output


def combined(output, inputs):
    """Stage a common namespace root without changing source package ownership."""
    output = Path(output).resolve()
    with tempfile.TemporaryDirectory(prefix="chupa-blood-") as temporary:
        root = Path(temporary)
        symbols = []
        host_imports = []
        for source in map(Path, inputs):
            if source.name == "package.blood":
                manifest = source.read_text()
                symbols.extend(re.findall(r'"chupa_(?:blood|engine)_\w+"', manifest))
                host_imports.extend(re.findall(r'"chupa_host_\w+"', manifest))
            else:
                shutil.copyfile(source, root / f"{source.parent.name}_{source.name}")
        (root / "root.blood").write_text("namespace chupa\n")
        declared = list(dict.fromkeys([*symbols, *host_imports]))
        (root / "package.blood").write_text(
            'Package {\n name: "chupa_engine"\n version: "0.1.0"\n entry: "chupa"\n'
            ' ffi: Ffi { symbols: [' + ", ".join(declared) + '] }\n}\n')
        subprocess.run(["blood", "build", "--emit", "staticlib", "--release", "--opt=2",
                        "--lto=off", f"--target={blood_target()}",
                        "--rt-prefix=chupa_engine", "-o", output], cwd=root, check=True)
        # A narrower entry silently omits sibling namespaces, even if their
        # symbols appear in the manifest. Check the complete public ABI.
        exported = subprocess.check_output(["nm", "-gU", output], text=True)
        missing = {name.strip('"') for name in symbols} - set(
            re.findall(r" T _(chupa_(?:blood|engine)_\w+)", exported))
        if missing:
            output.unlink()
            raise RuntimeError(f"Blood omitted exports: {sorted(missing)}")


def merge(output, inputs):
    """Flatten Blood archives under unique member names before merging."""
    output = Path(output).resolve()
    objects = [str(Path(item).resolve()) for item in inputs if Path(item).suffix != ".a"]
    archives = [Path(item).resolve() for item in inputs if Path(item).suffix == ".a"]
    with tempfile.TemporaryDirectory(prefix="chupa-blood-merge-") as temporary:
        root = Path(temporary)
        ar = os.environ.get("AR", "ar")
        for index, archive in enumerate(archives):
            folder = root / str(index)
            folder.mkdir()
            subprocess.run([ar, "-x", str(archive)], cwd=folder, check=True)
            for member in sorted(folder.glob("*.o")):
                renamed = folder / f"blood{index}_{member.name}"
                member.rename(renamed)
                objects.append(str(renamed))
        output.unlink(missing_ok=True)
        subprocess.run(["libtool", "-static", "-o", str(output), *objects], check=True)


if __name__ == "__main__" and len(sys.argv) > 2 and sys.argv[1] == "merge":
    merge(sys.argv[2], sys.argv[3:])
elif __name__ == "__main__" and len(sys.argv) > 2 and sys.argv[1] == "combined":
    combined(sys.argv[2], sys.argv[3:])
