#!/usr/bin/env python3
"""gcc.py: the compiler with arm.py's part, for a make.py that calls build.py's GCC itself."""
import sys; argv = sys.argv[1:]; sys.argv = [sys.argv[0], "--gcc"]; sys.dont_write_bytecode = True
import os; sys.path.insert(0, os.path.dirname(os.path.realpath(__file__)))
import build; sys.exit(build.gcc(argv))
