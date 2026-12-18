"""Copy the TFLM sources needed for a bare-metal build into Project/tflm.
Usage: python gather_tflm.py <tflite-micro repo> <flatbuffers tarball> <dest>"""
import re, shutil, sys, tarfile, tempfile
from pathlib import Path

repo, fb_tgz, dest = Path(sys.argv[1]), Path(sys.argv[2]), Path(sys.argv[3])
mic = repo / "tensorflow/lite/micro"
excl = re.compile(r"(_test|_test_helpers|_flexbuffers_generated_data)\.(cc|h)$|/\.")
# sources, mirroring cmake/tflm_sources.cmake (system impls are provided by us)
skip = {"debug_log.cc", "micro_time.cc", "system_setup.cc", "test_helpers.cc",
        "mock_micro_graph.cc", "fake_micro_context.cc", "hexdump.cc",
        "kernel_runner.cc"}  # test-only helpers
src_globs = ["*.cc", "arena_allocator/*.cc", "memory_planner/*.cc",
             "kernels/internal/*.cc", "kernels/*.cc"]
n = 0
for g in src_globs:
    for f in mic.glob(g):
        if excl.search(f.as_posix()) or f.name in skip or "test" in f.name:
            continue
        out = dest / f.relative_to(repo); out.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(f, out); n += 1
# all headers under tensorflow/ except tests, examples, tools
for f in (repo / "tensorflow").rglob("*.h"):
    p = f.as_posix()
    if "/examples/" in p or "/tools/" in p or "/python/" in p or "_test" in f.name:
        continue
    out = dest / f.relative_to(repo); out.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(f, out)
# signal headers (kernels/micro_ops.h includes them)
for f in (repo / "signal").rglob("*.h"):
    p = f.as_posix()
    if "testdata" in p or "_test" in f.name or "tensorflow_core" in p:
        continue
    out = dest / f.relative_to(repo); out.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(f, out)
# flatbuffers headers
with tempfile.TemporaryDirectory() as t, tarfile.open(fb_tgz) as tf:
    tf.extractall(t)
    inc = next(Path(t).glob("flatbuffers-*/include/flatbuffers"))
    shutil.copytree(inc, dest / "flatbuffers", dirs_exist_ok=True)
print(n, "sources copied to", dest)
