#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
# Copyright (C) 2026 Charles Vestal
# Copyright (C) 2026 Tomorrow's Man (SAMSARA)
"""Make the SAMSARA site for GitHub Pages (https://tomorrowsman.github.io/fm1-samsara/), from AMB-1's:

  index.html                  what SAMSARA is, and the ways in: listen, manual, source (and, with a release
                              package, install and download)
  img/                        screenshots (docs/img)
  emu/                        SAMSARA in the browser (app/build/emu, from ./build.sh --web)
  words/                      the screen reader's words files (app/web/words, from app/words.tsv)
  manual/index.html, img/     the manual (fm1-base's tools/manual_html.py, from docs/MANUAL.md)
 with a release package only:
  install/index.html          fm1-base's web installer (base/web/installer.html, with fm1pkg.js, fm1ota.js and
                              the package's metadata inlined; Chrome or Edge, Web MIDI)
  firmware/samsara-VERSION.fwsc   the package the installer writes; also the download

  tools/make_pages.py OUT_DIR                                          the player's site, no package
  tools/make_pages.py OUT_DIR app/build/samsara-1.0.fwsc 1.0           with the installer and the download

A package must be a release build (./build.sh --release X.Y): its identity, FM-1_108XXYYZZ, is what
the installer checks the download against and what the FM-1 reports after the install."""
import hashlib
import html
import json
import re
import shutil
import subprocess
import sys
from pathlib import Path

SRC = Path(__file__).resolve().parents[1]
BASE = SRC / "base"
sys.path.insert(0, str(BASE / "tools"))
from make_site import MBOOT_VERSION, product_of, read_conf, strip_module  # noqa: E402  (fm1-base's: the package format)

NAME = "ASTRODRIFT"

LANDING = """<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>ASTRODRIFT · Generative space ambience for the FM-1</title>
<meta name="description" content="__TAGLINE__. A fork of SAMSARA and AMB-1 for the M-VAVE FM-1; listen in the browser.">
<meta name="theme-color" content="#040612">
<style>
/* the firmware's own colours (app/ui.c): deep space, a cyan accent, warm planets */
:root { --bg: #040612; --panel: #0c1230; --line: #1c2850; --dim: #8fa3c8; --ink: #e6ecf8; --acc: #5cd6ee; --warm: #ec7c48;
        color-scheme: dark; }
html { background: var(--bg); }
body { background: radial-gradient(ellipse at 50% -10%, #0e1a46 0%, var(--bg) 55%) fixed; color: var(--ink); margin: 0; padding-inline: 16px; padding-block: 48px 64px;
       font: 400 17px/1.6 "Helvetica Neue", Helvetica, Arial, sans-serif; }
main { max-width: 42rem; margin: 0 auto; }
h1 { font-size: 3rem; font-weight: 300; line-height: 1; letter-spacing: .18em; margin: 0 0 .3rem; color: var(--acc); }
.sub { text-transform: uppercase; letter-spacing: .1em; font-size: .9rem; margin: 0 0 .5rem; color: var(--ink); }
.for { font-style: italic; color: var(--dim); margin: 0 0 1.2rem; padding-bottom: .8rem; border-bottom: 1px solid var(--line); }
h2 { font-size: 1.1rem; font-weight: 400; text-transform: uppercase; letter-spacing: .08em; margin: 2.4rem 0 .6rem;
     padding-top: .6rem; border-top: 1px solid var(--line); color: var(--acc); }
.lede { font-size: 1.15rem; margin: 0 0 1.6rem; max-width: 36rem; }
.shots { display: grid; grid-template-columns: repeat(auto-fit, minmax(150px, 1fr)); gap: 12px; margin: 0 0 1.8rem; }
.shots img { width: 100%; height: auto; image-rendering: pixelated; border: 1px solid var(--line); border-radius: 4px; }
.ways { display: grid; gap: 10px; margin: 0 0 1rem; }
.ways a { display: block; text-decoration: none; color: var(--ink); background: var(--panel); border: 1px solid var(--line); padding: 12px 16px; border-radius: 4px; }
.ways a:first-child { border-color: var(--acc); }
.ways a:hover, .ways a:focus-visible { background: var(--line); }
.ways a:focus-visible { outline: 3px solid var(--acc); outline-offset: 2px; }
a:focus-visible { outline: 2px solid var(--acc); outline-offset: 2px; }
.ways strong { font-weight: 400; font-size: 1.15rem; text-transform: uppercase; letter-spacing: .06em; display: block; color: var(--acc); }
.ways span { color: var(--dim); font-size: .95rem; }
.ways em.v { font-style: normal; text-transform: none; letter-spacing: 0; }
ul.garden { padding-left: 1.2rem; margin: 0 0 1rem; }
ul.garden li { margin: 0 0 .4rem; }
ul.garden li::marker { color: var(--acc); }
table.snd { border-collapse: collapse; width: 100%; margin: 0 0 1rem; font-size: .95rem; }
table.snd th, table.snd td { text-align: left; padding: 6px 8px; border-bottom: 1px solid var(--line); vertical-align: top; }
table.snd th { color: var(--acc); font-weight: 400; text-transform: uppercase; letter-spacing: .06em; font-size: .85rem; }
p.small { color: var(--dim); font-size: .9rem; }
a { color: var(--ink); text-decoration-color: var(--acc); text-decoration-thickness: 2px; text-underline-offset: 3px; }
code { font-size: .9em; }
</style>
</head>
<body>
<main>
<h1>ASTRODRIFT</h1>
<p class="sub">Generative space ambience for the M-VAVE FM-1</p>
<p class="for">A slow, endless piece for exploring the dark.</p>
<p class="lede">ASTRODRIFT turns the FM-1 into a space-ambient piece that plays itself and changes over hours, like the
music of an unhurried voyage between worlds. Pads, bells and bass drift through harmonies and colours; every so often
the whole piece ebbs nearly to silence and returns. On the screen a star, a planet or a black hole turns with the
tempo, and the notes orbit it.</p>
<div class="shots">
  <img src="img/screen-home.png" width="240" height="240" alt="ASTRODRIFT's home screen: a star turning inside the ring of notes, planets and moons in orbit">
  <img src="img/screen-explorer.png" width="240" height="240" alt="The Explorer pad: a rocky planet of seas, green land and brown patches">
  <img src="img/screen-wormhole.png" width="240" height="240" alt="The Wormhole pad: a spiral of light turning round a bright mouth">
  <img src="img/screen-blackhole.png" width="240" height="240" alt="The Abyss pad: a black hole with its glowing disc">
  <img src="img/screen-sounds.png" width="240" height="240" alt="The Sounds page, where the pad, the bells and the bass each pick one of twelve sounds">
  <img src="img/screen-card.png" width="240" height="240" alt="A card shown when a layer's button is held: the sound picked, 1 of 12">
</div>
<nav class="ways" aria-label="Get ASTRODRIFT">
  <a href="emu/"><strong>Listen in the browser</strong><span>No FM-1 needed: it runs the same code as the instrument. Press the page once to start the sound, then leave it playing, or turn the knobs with a mouse, a touch screen or the keyboard.</span></a>
__INSTALL__  <a href="manual/"><strong>Manual</strong><span>The platform's manual (written for SAMSARA, which ASTRODRIFT grew from): the pages, the keys and the knobs.</span></a>
__DOWNLOAD__  <a href="__REPO__"><strong>Source</strong><span>On GitHub under MPL-2.0. A fork of SAMSARA by Tomorrow's Man, which is a fork of AMB-1 by Charles Vestal, built on fm1-base and felucca-bsp, which grew out of Felucca by Hügelton Instruments.</span></a>
</nav>

<h2>Twelve sounds for each layer</h2>
<p>Hold a layer's button (ENV for the pad, ARP for the bells, LFO for the bass) to step to the next sound; a card says which. Press the button twice for the Sounds page.</p>
<table class="snd">
<tr><th>Pad</th><td>Abyss (black hole), Wormhole, Binary Star, Aurora (nebula), Glass (neutron star), Hollow (ring nebula), Quasar, Solar (star), Pulsar, Nova (supernova remnant), Drift (comet), Explorer (rocky planet)</td></tr>
<tr><th>Bells</th><td>Chime, Glass, Plink, Wood, Gong, Crystal, Bowl, Steel, Beacon, Saw, Square, Scan</td></tr>
<tr><th>Bass</th><td>Sub, Triangle, Drone, Pulse, Void, Reactor, Hum, Thrum, Breath, Tidal, Singularity, Scraper</td></tr>
</table>

<h2>The piece</h2>
<ul class="garden">
  <li>A breathing <b>pad</b>, soft <b>bells</b>, a gliding <b>bass</b> and a rare low <b>ground</b> come and go like weather, through a tape echo and a wandering plate.</li>
  <li>Four knobs: <b>Mood</b> (dark to bright), <b>Density</b>, <b>Drift</b> (the pace of all change; fully down, it holds) and <b>Space</b> (near to far).</li>
  <li>Eight pieces: <b>Cryosleep</b>, <b>Derelict</b>, <b>Hyperlane</b>, <b>Terraform</b>, <b>Perihelion</b>, <b>Aphelion</b>, <b>Horizon</b> and <b>Pulsar</b>. The keys are the scale, with space scales among them: each key adds its note or takes it out.</li>
</ul>
<p>ASTRODRIFT is a fork of <a href="https://github.com/tomorrowsman/fm1-samsara">SAMSARA</a> by Tomorrow's Man, itself a fork of
<a href="https://github.com/charlesvestal/fm1-amb">AMB-1</a> by Charles Vestal. The engine, the pages and the whole platform are theirs;
ASTRODRIFT's own part is the space sounds, the pieces and the look.</p>
<p class="small">Installing a firmware on an FM-1 is at your own risk. To go back to the official firmware, use
M-VAVE's own updater, M-UPGRADE, from <a href="https://www.m-vave.com/download">m-vave.com/download</a>.
M-VAVE and FM-1 are trademarks of their owners. ASTRODRIFT is not affiliated with M-VAVE.</p>
</main>
</body>
</html>
"""

WAY_INSTALL = """  <a href="install/"><strong>Install <em class="v">v__VERSION__</em></strong><span>Connect your FM-1 by USB and install from Chrome or Edge. There's nothing to install on your computer.</span></a>
"""
WAY_DOWNLOAD = """  <a href="firmware/__PKG__"><strong>Download <em class="v">__PKG__</em></strong><span>For the command-line installer: <code>python3 base/tools/fm1_install.py __PKG__</code></span></a>
"""


def installer(pkg, version, out, conf, repo):
    """install/ and firmware/: fm1-base's installer page around a release package; the package's file name"""
    raw = pkg.read_bytes()
    product = product_of(raw)
    prefix = conf.get("id_prefix", "FM-1_108")
    if not re.fullmatch(re.escape(prefix) + r"\d{6}", product):
        raise SystemExit(f"{pkg}: identity {product!r}: make a release build (./build.sh --release X.Y)")
    if b"FELUCCA-LOADER-1" not in raw:
        raise SystemExit(f"{pkg}: no update loader in it")
    name = f"astrodrift-{re.sub(r'[^A-Za-z0-9.-]', '-', version)}.fwsc"
    for d in ("install", "firmware"):
        (out / d).mkdir(parents=True)
    shutil.copy(pkg, out / "firmware" / name)
    page = (BASE / "web" / "installer.html").read_text(encoding="utf-8")
    # fm1ports.js first: fm1ota.js uses its PORT_NAMES (fm1-base's make_site inlines the three, in this order)
    lib = "\n".join(strip_module((BASE / "web" / f).read_text(encoding="utf-8"))
                    for f in ("fm1ports.js", "fm1pkg.js", "fm1ota.js"))
    # m-bootloader (MIT), which the installer offers to install after SAMSARA, with its licence (as fm1-base's make_site)
    boot = BASE / "web" / "m-bootloader" / f"fm1-uboot-{MBOOT_VERSION}.fwsc"
    boot_name = f"m-bootloader-{MBOOT_VERSION}.fwsc"
    shutil.copy(boot, out / "firmware" / boot_name)
    shutil.copy(BASE / "web" / "m-bootloader" / "LICENSE", out / "firmware" / "m-bootloader-LICENSE.txt")
    meta = json.dumps({"version": version, "product": product, "pkg": "../firmware/" + name,
                       "backup": bool(conf.get("backup")),
                       "boot": {"pkg": "../firmware/" + boot_name, "version": MBOOT_VERSION,
                                "sha256": hashlib.sha256(boot.read_bytes()).hexdigest()}})
    for mark in ("/*LIB*/", "/*META*/", "/*APP*/"):
        if page.count(mark) != 1:
            raise SystemExit(f"base/web/installer.html must contain {mark} once")
    for key, val in (("NAME", NAME), ("REPO", repo), ("REPO_SHORT", re.sub(r"^https?://", "", repo)),
                     ("LICENSE", conf.get("licence", "MPL-2.0")), ("CREDITS", " " + conf.get("credits", "")),
                     ("RES", "ASTRODRIFT's data"), ("RES_JA", "ASTRODRIFT のデータ")):
        page = page.replace("{{" + key + "}}", val)
    # the firmware's own steps around an install (fm1.toml install_app; base/web/installer.html APP): none here
    app_js = (SRC / "app" / conf["install_app"]).read_text(encoding="utf-8") if conf.get("install_app") else "null"
    (out / "install" / "index.html").write_text(page.replace("/*LIB*/", lib).replace("/*META*/", meta)
                                                .replace("/*APP*/", app_js), encoding="utf-8")
    return name, product, len(raw)


def main(out, pkg=None, version=None):
    out = Path(out)
    conf = read_conf(SRC / "app" / "fm1.toml")
    repo = conf["repo"]
    if out.exists():
        shutil.rmtree(out)
    (out / "manual").mkdir(parents=True)
    install = download = ""
    said = "no package"
    if pkg:
        name, product, size = installer(Path(pkg), version, out, conf, repo)
        install = WAY_INSTALL.replace("__VERSION__", html.escape(version))
        download = WAY_DOWNLOAD.replace("__PKG__", name)
        said = f"install/ ({product}), firmware/{name} ({size} B)"
    # the manual (a complete page; its images beside it)
    subprocess.run([sys.executable, str(BASE / "tools" / "manual_html.py"), str(SRC / "docs" / "MANUAL.md"),
                    str(out / "manual" / "index.html"), "--name", NAME, "--repo", repo,
                    "--tagline", conf.get("tagline", "")], check=True, capture_output=True)
    shutil.copytree(SRC / "docs" / "img", out / "manual" / "img")
    # the landing page and its screenshots
    shutil.copytree(SRC / "docs" / "img", out / "img")
    (out / "index.html").write_text(LANDING.replace("__INSTALL__", install).replace("__DOWNLOAD__", download)
                                    .replace("__TAGLINE__", html.escape(conf.get("tagline", ""), quote=True))
                                    .replace("__REPO__", repo), encoding="utf-8")
    emu = SRC / "app" / "build" / "emu"
    if (emu / "app.wasm").exists():
        shutil.copytree(emu, out / "emu", ignore=shutil.ignore_patterns("o2", "web", "*.o"))   # (not the build's leftovers)
    else:
        print("note: no app/build/emu/app.wasm (./build.sh --web needs Emscripten): the site has no browser player")
    # the screen reader's words files (fm1-reader): every one ever made, for the devices that point at them
    shutil.copytree(SRC / "app" / "web" / "words", out / "words")
    (out / ".nojekyll").write_text("")
    print(f"site: {out}: index.html, manual/, emu/, words/, {said}")


if __name__ == "__main__":
    if len(sys.argv) not in (2, 4):
        sys.exit(__doc__)
    main(*sys.argv[1:])
