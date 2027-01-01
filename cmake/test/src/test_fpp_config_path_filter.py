####
# test_fpp_config_path_filter.py:
#
# Tests the script reporting FPP errors at configuration sources rather than their build cache copies.
####
import subprocess
import sys

from . import settings

FILTER = (
    settings.FRAMEWORK_PATH
    / "cmake"
    / "autocoder"
    / "scripts"
    / "fpp_config_path_filter.py"
)


def run_filter(tmp_path, map_content, arguments):
    """Run the filter with the supplied map content and tool arguments"""
    map_file = tmp_path / "map.txt"
    map_file.write_bytes(map_content)
    return subprocess.run(
        [sys.executable, str(FILTER), str(map_file)] + arguments, capture_output=True
    )


def run_printing(tmp_path, map_content, stderr, return_code=0):
    """Run the filter around a tool printing the supplied bytes to standard error"""
    program = (
        "import sys; sys.stderr.buffer.write(bytes.fromhex(sys.argv[1])); "
        "print('stdout'); sys.exit(int(sys.argv[2]))"
    )
    arguments = [sys.executable, "-c", program, stderr.hex(), str(return_code)]
    return run_filter(tmp_path, map_content, arguments)


def test_filter_rewrites_whole_paths_only(tmp_path):
    """Test that mapped paths are rewritten and paths merely containing one are not"""
    mapped = b"/cache/config/A.fpp\n/source/A.fpp\n"
    stderr = b"/cache/config/A.fpp:1.2\n/x/cache/config/A.fpp:1\n/cache/config/A.fppx\n"
    process = run_printing(tmp_path, mapped, stderr, return_code=3)
    assert process.returncode == 3, "Tool return code not preserved"
    assert process.stdout.splitlines() == [b"stdout"], "Standard output changed"
    assert process.stderr == (
        b"/source/A.fpp:1.2\n/x/cache/config/A.fpp:1\n/cache/config/A.fppx\n"
    )


def test_filter_ignores_blank_map_lines(tmp_path):
    """Test that a blank map entry maps nothing"""
    process = run_printing(tmp_path, b"\n/source/A.fpp\n", b"/cache/A.fpp: text\n")
    assert process.stderr == b"/cache/A.fpp: text\n"


def test_filter_preserves_undecodable_bytes(tmp_path):
    """Test that bytes that are not valid text pass through unchanged"""
    mapped = b"/cache/config/A.fpp\n/source/A.fpp\n"
    process = run_printing(tmp_path, mapped, b"/cache/config/A.fpp: \xff\xfe\n")
    assert process.stderr == b"/source/A.fpp: \xff\xfe\n"


def test_filter_reports_missing_tool(tmp_path):
    """Test that a tool that cannot be run fails with an error message and no traceback"""
    process = run_filter(tmp_path, b"", [str(tmp_path / "no-such-tool")])
    assert process.returncode == 1
    assert b"[ERROR] Failed to run" in process.stderr
    assert b"Traceback" not in process.stderr
