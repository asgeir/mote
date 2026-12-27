#!/usr/bin/env python3
"""Gets vcpkg for Mote's build (design 0002, D3), at the baseline vcpkg.json pins.

    python3 tools/bootstrap_vcpkg.py      # or: mise run bootstrap

Clones https://github.com/microsoft/vcpkg into .cache/vcpkg (where CMakeLists.txt looks
when VCPKG_ROOT isn't set), checks out the "builtin-baseline" commit and builds the vcpkg
tool. Run it again after the baseline changes; it fetches only what is missing. The
packages vcpkg builds are cached apart, in ~/.cache/vcpkg/archives.

With VCPKG_ROOT set, that checkout is yours and may serve other projects: this only
checks that it has the baseline (manifest mode needs the commit, not a checkout of it),
and changes nothing.
"""

import json
import os
import pathlib
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
REPOSITORY = "https://github.com/microsoft/vcpkg"


def git(*args, cwd=None, check=True):
    return subprocess.run(["git", *args], cwd=cwd, check=check, capture_output=True, text=True)


def has_commit(repository, commit):
    return git("cat-file", "-e", f"{commit}^{{commit}}", cwd=repository,
               check=False).returncode == 0


def check_own_vcpkg(target, baseline):
    """A VCPKG_ROOT the developer set: look, don't touch."""
    if not (target / "scripts" / "buildsystems" / "vcpkg.cmake").exists():
        sys.exit(f"bootstrap_vcpkg: VCPKG_ROOT is {target}, which isn't a vcpkg checkout. "
                 "Unset VCPKG_ROOT to have one made in .cache/vcpkg.")
    if not has_commit(target, baseline):
        sys.exit(f"bootstrap_vcpkg: the vcpkg in {target} doesn't have Mote's baseline "
                 f"{baseline[:12]}: run `git pull` there, or unset VCPKG_ROOT to have one "
                 "made in .cache/vcpkg.")
    print(f"vcpkg in {target} has Mote's baseline {baseline[:12]}; left as it is")


def main():
    baseline = json.loads((ROOT / "vcpkg.json").read_text())["builtin-baseline"]
    if os.environ.get("VCPKG_ROOT"):
        check_own_vcpkg(pathlib.Path(os.environ["VCPKG_ROOT"]), baseline)
        return
    target = ROOT / ".cache" / "vcpkg"

    if not (target / ".git").exists():
        print(f"Cloning vcpkg into {target}")
        target.parent.mkdir(parents=True, exist_ok=True)
        # Blobs come on demand: the ports' history is large, and only one commit is needed.
        subprocess.run(["git", "clone", "--filter=blob:none", "--no-checkout", REPOSITORY,
                        str(target)], check=True)
    if not has_commit(target, baseline):
        print(f"Fetching vcpkg's baseline {baseline[:12]}")
        subprocess.run(["git", "fetch", "--filter=blob:none", "origin", baseline], cwd=target,
                       check=True)
    # Always: a clone made with --no-checkout has HEAD at the baseline and no files yet.
    subprocess.run(["git", "-c", "advice.detachedHead=false", "checkout", "--quiet", "--detach",
                    baseline], cwd=target, check=True)

    tool = target / ("vcpkg.exe" if os.name == "nt" else "vcpkg")
    script = target / ("bootstrap-vcpkg.bat" if os.name == "nt" else "bootstrap-vcpkg.sh")
    # The bootstrap script downloads the vcpkg tool that this baseline names.
    subprocess.run([str(script), "-disableMetrics"], cwd=target, check=True)
    if not tool.exists():
        sys.exit(f"bootstrap_vcpkg: {tool} wasn't built")
    print(f"vcpkg is ready in {target}")


if __name__ == "__main__":
    main()
