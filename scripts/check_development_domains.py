"""Guard explicit experimental source dependencies in product code/build files."""

import re
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
PRODUCT = ("src/", "lib/", "components/", "web/src/")
FORBIDDEN = re.compile(r"(?:^|[/\\])(?:tools/ml|notebooks|test/lab|tests)(?:[/\\]|$)")
CPP = re.compile(r'^\s*#\s*include\s*[<"]([^>"]+)[>"]', re.M)
TS = re.compile(r"""(?:\bfrom\s*|\bimport\s*(?:\(\s*)?|\brequire\s*\(\s*)["']([^"']+)["']""")
CMAKE = re.compile(r'(?:"([^"\n]+)"|([^\s()"]+))')


def violations(path, source):
    if not path.startswith(PRODUCT) and path != "CMakeLists.txt":
        return []
    p = Path(path)
    if any(part in {"test", "tests", "third_party", "vendor", "__tests__"} for part in p.parts):
        return []
    if re.search(r"\.(?:test|spec)\.[cm]?[jt]sx?$", path):
        return []
    if p.suffix in {".c", ".cc", ".cpp", ".h", ".hpp"}:
        refs = CPP.findall(source)
    elif p.suffix in {".ts", ".tsx", ".js", ".jsx", ".mjs"}:
        refs = TS.findall(source)
    elif p.name == "CMakeLists.txt" or p.suffix == ".cmake":
        source = "\n".join(line.split("#", 1)[0] for line in source.splitlines())
        refs = [a or b for a, b in CMAKE.findall(source)]
    else:
        return []
    return [
        f"{path}: forbidden research/test dependency {ref}" for ref in refs if FORBIDDEN.search(ref)
    ]


def main():
    tracked = subprocess.check_output(["git", "ls-files", "-z"], cwd=ROOT).decode().split("\0")
    errors = []
    for path in tracked:
        if path and (path.startswith(PRODUCT) or path == "CMakeLists.txt"):
            file = ROOT / path
            if file.is_file() and (
                file.suffix
                in {
                    ".c",
                    ".cc",
                    ".cpp",
                    ".h",
                    ".hpp",
                    ".ts",
                    ".tsx",
                    ".js",
                    ".jsx",
                    ".mjs",
                    ".cmake",
                }
                or file.name == "CMakeLists.txt"
            ):
                errors.extend(violations(path, file.read_text(encoding="utf-8", errors="replace")))
    for error in errors:
        print(error)
    if errors:
        return 1
    print("DEVELOPMENT_DOMAIN_BOUNDARY_PASS (explicit source dependencies)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
