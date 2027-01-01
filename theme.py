#!/usr/bin/env python3
"""7OSML futuristic look. Styles only. Run last, just before make."""
PAGE = "payload/screen/page.html"
CSS = r"""
/* 7OSML theme */
:root { --cream: #f4f7ff; --quiet: rgba(214, 222, 240, .66); --rose: #ff1744; --amber: #ffb020; --aqua: #ff3b5c; --ink: #05060a; }
html, body { background: #05060a; }
body { background:
    linear-gradient(rgba(255, 23, 68, .07) .1rem, transparent .1rem) 0 0 / 4rem 4rem,
    linear-gradient(90deg, rgba(255, 23, 68, .07) .1rem, transparent .1rem) 0 0 / 4rem 4rem,
    radial-gradient(ellipse at 85% 0%, rgba(255, 23, 68, .32), transparent 55%),
    radial-gradient(ellipse at 0% 100%, rgba(120, 0, 40, .45), transparent 55%),
    #05060a; }
.stage > .brand { top: 2.4rem; width: 90rem; padding-bottom: .9rem; font-size: 2.8rem; letter-spacing: .5em; color: #fff;
  text-shadow: 0 0 1.2rem rgba(255, 23, 68, .9); border: 0; border-bottom: .15rem solid rgba(255, 23, 68, .35); }
.stage > .brand::after { content: ""; position: absolute; left: 0; bottom: -.25rem; width: 16rem; height: .35rem; background: #ff1744; box-shadow: 0 0 1.4rem #ff1744; }
h1 { text-transform: uppercase; letter-spacing: .12em; font-size: 4rem; }
.list { border-top: .15rem solid rgba(255, 23, 68, .35); }
.row, .row:first-child { height: 6rem; margin-bottom: .6rem; padding: 0 1rem 0 1.8rem; border: .1rem solid rgba(255, 255, 255, .09); border-left: .45rem solid #ff1744;
  border-radius: .3rem 1.4rem .3rem .3rem; background: linear-gradient(90deg, rgba(255, 23, 68, .16), rgba(255, 255, 255, .035) 45%); }
.row.idle { border-left-color: #4a4f60; background: rgba(255, 255, 255, .03); }
.row.warn { border-left-color: #ffb020; }
.row b { font-size: 2.4rem; letter-spacing: .04em; }
button { border: .15rem solid rgba(255, 23, 68, .7); border-radius: .3rem 1.2rem .3rem 1.2rem; text-transform: uppercase; letter-spacing: .14em;
  font-size: 1.55rem; background: rgba(255, 23, 68, .1); color: #fff; }
button:hover { background: rgba(255, 23, 68, .3); }
button:focus { outline: .25rem solid #fff; outline-offset: .2rem; box-shadow: 0 0 2rem rgba(255, 23, 68, .95); }
button.main, button.lit { border-color: #ff1744; background: #ff1744; color: #fff; }
button.main:hover, button.lit:hover { background: #ff4766; }
.mods > .corner:not(#toUsb) { right: 29rem !important; padding: 0 1.2rem; letter-spacing: .06em; }
.mods > .corner:not(#toUsb) + .corner:not(#toUsb) { right: 46rem !important; }
.stage > .about { left: auto; right: var(--margin); top: 54rem; }
.track { background: rgba(255, 255, 255, .1); }
.fill, .whole { box-shadow: 0 0 1.4rem #ff1744; }
"""
s = open(PAGE, encoding="utf-8").read()
if s.count("</style>") != 1:
    raise SystemExit("theme.py: expected one </style>")
open(PAGE, "w", encoding="utf-8").write(s.replace("</style>", CSS + "</style>"))
print("7OSML theme ready")
