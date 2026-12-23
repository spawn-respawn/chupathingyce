"""Shared Ninja rules for optional Blood static-library packages."""

import os
import subprocess
import sys
import tempfile
from pathlib import Path


def package_archive(n, *, name, package, output, target, rt_prefix, after=None):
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
               *sorted(path for path in package.glob("*.blood") if path.name != "package.blood"),
               Path("workspace.blood")]
    n.build(outputs=output, rule=rule, inputs=sources, implicit=[after] if after else None,
            variables={"blood_target": target, "blood_rt_prefix": rt_prefix})
    return output


def merge_static_archives(n, *, name, output, inputs):
    rule = f"{name}_blood_merge"
    n.rule(name=rule, command="$python tools/blood_build.py merge $out $in", description=f"{name} archive")
    n.build(outputs=output, rule=rule, inputs=inputs, implicit=[Path(__file__)])
    return output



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
