#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
# Copyright (C) 2026 ASTRODRIFT
"""Gives the browser player (app/build/emu/index.html, made by ./build.sh --web) ASTRODRIFT's name and deep-space colours.
   tools/theme_emu.py app/build/emu/index.html"""
import sys
from pathlib import Path

p = Path(sys.argv[1])
s = p.read_text(encoding="utf-8")
css = """<style>
/* ASTRODRIFT: deep space, in every mode */
:root:root:root { --ground: #040612; --ink: #e6ecf8; --muted: #8fa3c8; --rule: #1c2850; --accent: #5cd6ee; --teal: #6cd8a8; --card: #0c1230;
                  --bad: #ff8a73; --focus: #79adff; color-scheme: dark; }
html { background: #040612; }
body { background: radial-gradient(ellipse at 50% -10%, #0e1a46 0%, #040612 55%) fixed; }
#go { background: #5cd6ee; color: #04121c; }
</style>
"""
if "ASTRODRIFT: deep space" not in s:
    s = s.replace("</head>", css + "</head>", 1)
s = s.replace("SAMSARA", "ASTRODRIFT").replace("#f28a5a", "#5cd6ee").replace("#ffb48a", "#a8ecf8").replace("#2a140a", "#04121c")
p.write_text(s, encoding="utf-8")
print("player themed:", p)
