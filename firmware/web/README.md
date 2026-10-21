# Browser Dial

The real firmware (`../src/main,game,gfx,ui,tour,audio.cpp`, unmodified) compiled
to WebAssembly with Emscripten. `stubs/` stands in for the hardware:

| Dial | Browser |
| --- | --- |
| GC9A01 (`pushImageDMA`) | `web::screen`, drawn into the pixel Dial canvas |
| FT3267 touch over I2C | pointer on the screen |
| G42 button, PCNT encoder | click/hold the ring, drag/scroll/arrow keys |
| NVS `Preferences` | `localStorage` (`lifedial.*`) |
| GPTimer + SDM buzzer | the 32 kHz sample ISR, run from WebAudio |

The page reports a press or tap as held until the firmware has polled it, so
short clicks survive slow frames. The serial harness commands work through
`Module._web_serial` (the TOUR button sends `tour`).

```
./build.sh          # -> dist/ (needs emsdk; ~/dev/ops/emsdk by default)
python3 -m http.server -d dist
```

Pushing to `master` runs `.github/workflows/web.yml`, which builds `dist/` and
force-pushes it as one commit to the `site` branch. The server serves a checkout
of `site` and pulls it every minute.
