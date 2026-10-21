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

## Page extras

- Installable app (`manifest.webmanifest`, `icons/` from the Dial sprite) and
  offline play (`sw.js`: network first, cached fallback).
- Options: sound, motion (freezes the swirl, tilt and wobble), keep screen on
  (Wake Lock), fullscreen, install.
- What's new: `build.sh` puts the last 12 commits in `version.json`; the page
  badges builds you haven't seen and offers a reload when a new one lands.
- Feedback: POSTs to `/api/feedback` on the same origin.

## Feedback endpoint

`server/feedback.py` (stdlib only) turns those POSTs into GitHub issues labelled
`feedback`, so the token never reaches the browser. It listens on
127.0.0.1:8738; the site's web server proxies `/api/` to it and must pass
`X-Forwarded-For` (the per-IP rate limit uses it). Limits: 5 per IP per hour,
60 per day, 16 KB per report.

```
GITHUB_TOKEN=... python3 server/feedback.py                       # production
FEEDBACK_DRY_RUN=1 python3 server/feedback.py --static dist       # local: site + API, prints issues
```
