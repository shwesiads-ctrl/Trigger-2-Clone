"""Run with: python3 tests/run_catalog_tests.py /path/to/JUCE-8.0.4

Linux requirements: g++ and libcurl development headers/libraries.
Uses a local HTTP fixture; no production server is contacted.
"""
import pathlib
import subprocess
import sys
import tempfile

root = pathlib.Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory(prefix="btrigger-tests-") as work:
    if sys.argv[1] == "--binary":
        binary = str(pathlib.Path(sys.argv[2]).resolve())
    else:
        modules = pathlib.Path(sys.argv[1]).resolve() / "modules"
        binary = str(pathlib.Path(work) / "catalog-tests")
        subprocess.run([
        "g++", "-std=c++17", "-O0", "-pthread",
        "-DJUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1",
        "-DJUCE_STANDALONE_APPLICATION=1", "-DJUCE_USE_CURL=1",
        "-DJUCE_MODAL_LOOPS_PERMITTED=1", f"-I{modules}", f"-I{root}",
        str(root / "tests/ServerCatalogTests.cpp"),
        str(modules / "juce_core/juce_core.cpp"),
        str(modules / "juce_core/juce_core_CompilationTime.cpp"),
        str(modules / "juce_events/juce_events.cpp"),
        "-lcurl", "-ldl", "-lrt", "-o", binary,
        ], check=True)
    server = subprocess.Popen(
        [sys.executable, str(root / "tests/catalog_fixture.py")],
        stdout=subprocess.PIPE, text=True,
    )
    try:
        url = server.stdout.readline().strip()
        subprocess.run([binary, url], check=True, timeout=25)
    finally:
        server.terminate()
        server.wait()
