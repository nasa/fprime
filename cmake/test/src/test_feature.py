####
# test_basic.py:
#
# Basic CMake tests.
#
####
import json
import platform

from . import cmake
from . import settings

TOOLCHAIN_NAME = "generic-native"


FEATURE_BUILD_RESULT = cmake.get_build(
    "FEATURE_BUILD",
    settings.DATA_DIR / "TestDeployment",
    {
        "FPRIME_FRAMEWORK_PATH": settings.FRAMEWORK_PATH,
        "FPRIME_PROJECT_ROOT": settings.DATA_DIR,
        "FPRIME_LIBRARY_LOCATIONS": ";".join(
            [
                str(settings.DATA_DIR / "test-fprime-library"),
                str(settings.DATA_DIR / "test-fprime-library2"),
            ]
        ),
        "CMAKE_TOOLCHAIN_FILE": str(
            settings.DATA_DIR
            / "test-fprime-library"
            / "cmake"
            / "toolchain"
            / f"{TOOLCHAIN_NAME}.cmake"
        ),
        "FPRIME_PLATFORM": platform.system(),
    },
    make_targets=[
        "TestDeployment",
        "test",
        "TestDeployment_test",
        "TestLibrary_TestComponent_test",
        "version",
        "TestRelative",
        "TestLinkDepends",
        "TestDependsLinks",
    ],
)

DUPLICATE_DIRECTIVE_BUILD_RESULT = cmake.get_build(
    "DUPLICATE_DIRECTIVE_BUILD",
    settings.DATA_DIR / "TestDeployment",
    {
        "FPRIME_FRAMEWORK_PATH": settings.FRAMEWORK_PATH,
        "FPRIME_PROJECT_ROOT": settings.DATA_DIR,
        "FPRIME_LIBRARY_LOCATIONS": ";".join(
            [
                str(settings.DATA_DIR / "test-fprime-library"),
                str(settings.DATA_DIR / "test-fprime-library2"),
            ]
        ),
        "CMAKE_TOOLCHAIN_FILE": str(
            settings.DATA_DIR
            / "test-fprime-library"
            / "cmake"
            / "toolchain"
            / f"{TOOLCHAIN_NAME}.cmake"
        ),
        "FPRIME_PLATFORM": platform.system(),
        "TEST_DUPLICATE_DIRECTIVE": "ON",
    },
    make_targets=[],
)


MISSING_LINKS_BUILD_RESULT = cmake.get_build(
    "MISSING_LINKS_BUILD",
    settings.DATA_DIR / "TestDeployment",
    {
        "FPRIME_FRAMEWORK_PATH": settings.FRAMEWORK_PATH,
        "FPRIME_PROJECT_ROOT": settings.DATA_DIR,
        "FPRIME_LIBRARY_LOCATIONS": ";".join(
            [
                str(settings.DATA_DIR / "test-fprime-library"),
                str(settings.DATA_DIR / "test-fprime-library2"),
            ]
        ),
        "CMAKE_TOOLCHAIN_FILE": str(
            settings.DATA_DIR
            / "test-fprime-library"
            / "cmake"
            / "toolchain"
            / f"{TOOLCHAIN_NAME}.cmake"
        ),
        "FPRIME_PLATFORM": platform.system(),
        "TEST_MISSING_LINKS": "ON",
    },
    make_targets=[],
)


def test_feature_run(FEATURE_BUILD):
    """Basic run test for feature build"""
    cmake.assert_process_success(FEATURE_BUILD)


def test_link_depends(FEATURE_BUILD):
    """LINK_DEPENDS directive sets the target property and builds successfully"""
    cmake.assert_process_success(FEATURE_BUILD)
    library_name = "libTestLinkDepends.a"
    output_path = FEATURE_BUILD["build"] / "lib" / TOOLCHAIN_NAME / library_name
    assert output_path.exists(), f"Failed to locate {library_name} in build output"


def test_depends_links(FEATURE_BUILD):
    """DEPENDS keeps a target name that collides with a local file; LINKS resolves library files"""
    cmake.assert_process_success(FEATURE_BUILD)
    library_name = "libTestDependsLinks.a"
    output_path = FEATURE_BUILD["build"] / "lib" / TOOLCHAIN_NAME / library_name
    assert output_path.exists(), f"Failed to locate {library_name} in build output"


def test_missing_links(MISSING_LINKS_BUILD):
    """A LINKS entry naming a file that does not exist fails configuration"""
    return_code, _, stderr = MISSING_LINKS_BUILD["cmake"]
    assert return_code != 0, "Missing LINKS file did not fail configuration"
    assert any(
        "does not exist but was specified as a LINKS" in line for line in stderr
    ), f"Missing LINKS file not reported:\n{''.join(stderr)}"


def test_feature_framework(FEATURE_BUILD):
    """Feature build check framework properly detected"""
    cmake.assert_process_success(FEATURE_BUILD)
    for module in settings.FRAMEWORK_MODULES + ["Svc_CmdDispatcher"]:
        library_name = f"lib{module}.a"
        output_path = FEATURE_BUILD["build"] / "lib" / TOOLCHAIN_NAME / library_name
        assert output_path.exists(), f"Failed to locate {library_name} in build output"


def test_feature_library(FEATURE_BUILD):
    """Feature build check libraries properly detected"""
    cmake.assert_process_success(FEATURE_BUILD)
    modules = ["TestLibrary_TestComponent", "TestLibrary2_TestComponent"]
    for module in modules:
        library_name = f"lib{module}.a"
        output_path = FEATURE_BUILD["build"] / "lib" / TOOLCHAIN_NAME / library_name
        assert output_path.exists(), f"Failed to locate {library_name} in build output"


def test_feature_deployment(FEATURE_BUILD):
    """Feature build check deployment properly detected"""
    cmake.assert_process_success(FEATURE_BUILD)
    library_name = "TestDeployment"
    output_path = FEATURE_BUILD["build"] / "bin" / TOOLCHAIN_NAME / library_name
    assert output_path.exists(), f"Failed to locate {library_name} in build output"


def test_feature_autocoder(FEATURE_BUILD):
    """Feature build check deployment properly detected"""
    cmake.assert_process_success(FEATURE_BUILD)
    for output_file in ["test-ac-1", "test-ac-2"]:
        output_path = FEATURE_BUILD["build"] / output_file
        assert output_path.exists(), f"Failed to locate {output_file} in build output"


def test_feature_targets(FEATURE_BUILD):
    """Feature build check deployment properly detected"""
    cmake.assert_process_success(FEATURE_BUILD)
    for output_file in [
        "global-test",
        "deployment-test",
        "TestLibrary_TestComponent-test",
    ]:
        output_path = FEATURE_BUILD["build"] / output_file
        assert output_path.exists(), f"Failed to locate {output_file} in build output"


def test_feature_version_info(FEATURE_BUILD):
    """Build and assert version files validity"""
    cmake.assert_process_success(FEATURE_BUILD)
    version_hpp = FEATURE_BUILD["build"] / "versions" / "version.hpp"
    version_json = FEATURE_BUILD["build"] / "versions" / "version.json"
    assert version_hpp.exists(), "Failed to locate version.hpp in build output"
    assert version_json.exists(), "Failed to locate version.json in build output"
    versions_dict = json.loads(version_json.read_text())
    for key in ["framework_version", "project_version", "library_versions"]:
        assert key in versions_dict, f"Failed to locate key: {key} in version.json"
    assert (
        "test-fprime-library" in versions_dict["library_versions"]
    ), "Library version missing "
    assert (
        "test-fprime-library2" in versions_dict["library_versions"]
    ), "Library version missing"
    assert (
        versions_dict["library_versions"]["test-fprime-library"]
        == versions_dict["framework_version"]
    ), "Library version mismatch"
    assert (
        versions_dict["library_versions"]["test-fprime-library2"]
        == versions_dict["framework_version"]
    ), "Library version mismatch"


def test_feature_installation(FEATURE_BUILD):
    """Run reference and assert reference targets exit"""
    cmake.assert_process_success(FEATURE_BUILD)
    deployment_name = "TestDeployment"
    for module in settings.FRAMEWORK_MODULES + [
        "Svc_CmdDispatcher",
        "TestLibrary_TestComponent",
        "TestLibrary2_TestComponent",
    ]:
        library_name = f"lib{module}.a"
        output_path = (
            FEATURE_BUILD["install"]
            / TOOLCHAIN_NAME
            / deployment_name
            / "lib"
            / "static"
            / library_name
        )
        assert output_path.exists(), f"Failed to locate {library_name} in build output"
    output_path = (
        FEATURE_BUILD["install"]
        / TOOLCHAIN_NAME
        / deployment_name
        / "bin"
        / deployment_name
    )
    assert output_path.exists(), "Failed to locate TestDeployment in build output"


def test_duplicate_directive(DUPLICATE_DIRECTIVE_BUILD):
    """A control directive repeated within one register_fprime_* call fails configuration"""
    return_code, _, stderr = DUPLICATE_DIRECTIVE_BUILD["cmake"]
    assert return_code != 0, "Duplicate directive did not fail configuration"
    assert any(
        "SOURCES supplied multiple times" in line for line in stderr
    ), f"Duplicate directive not reported:\n{''.join(stderr)}"


def test_sub_build(FEATURE_BUILD):
    """Test that the sub buil process builds"""
    output_paths = [
        # Test that a file in the sub build exists
        FEATURE_BUILD["build"] / f"sub-build-test-sub-build" / "sub-test",
        # Test the sub build could "return" files to the primary build
        FEATURE_BUILD["build"] / "sub-test",
    ]
    for output_path in output_paths:
        assert output_path.exists(), "Failed to locate sub-build artifact"
