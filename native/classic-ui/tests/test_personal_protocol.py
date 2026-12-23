"""Compile the native personal-data parser; no network or credentials are used."""
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

parser = argparse.ArgumentParser()
parser.add_argument('--cxx', default=shutil.which('g++'))
args = parser.parse_args()
if not args.cxx:
    parser.error('Pass the pinned compiler with --cxx')
compiler = Path(args.cxx).resolve()
environment = dict(os.environ, PATH=str(compiler.parent) + os.pathsep + os.environ['PATH'])
with tempfile.TemporaryDirectory(prefix='retrocycles-personal-test-') as directory:
    executable = Path(directory) / ('personal.exe' if os.name == 'nt' else 'personal')
    subprocess.run([str(compiler), '-std=c++14', '-Wall', '-Wextra', '-pedantic',
                    str(Path(__file__).with_name('personal_protocol.cpp')), '-o', str(executable)], env=environment, check=True)
    subprocess.run([str(executable)], env=environment, check=True)
