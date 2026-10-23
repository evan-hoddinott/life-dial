// Adaptive soundtrack: two sample-locked loops (main + tense) and two stings,
// made in ~/dev/personal-projects/music-lab (songs/dial_theme.py, songs/stings.py).
// The tense layer fades in as the lowest living life total drops; a player
// going out plays LOSE, the last one standing plays WIN.

const LOOP_S = 38.4;  // 16 bars at 100 bpm, exact; loopEnd trims any codec padding
const VOLUME = 0.5;

// 0 while everyone is above half their starting life, 1 at a fifth or below (or 7+ poison).
export function tension(tb) {
  if (!tb || !tb.started || tb.finished || tb.players < 2) return 0;
  let worst = 0;
  for (let p = 0; p < tb.players; ++p) {
    if (tb.dead[p]) continue;
    const ratio = tb.life[p] / Math.max(1, tb.startLife);
    worst = Math.max(worst, (0.5 - ratio) / 0.3, (tb.poison[p] - 4) / 3);
  }
  return Math.min(1, Math.max(0, worst));
}

export class Music {
  constructor(base) {
    this.base = base;
    this.ac = null;
    this.on = true;
    this.lastAlive = -1;
    this.restoreAt = 0;
  }

  async start() {
    if (this.ac) return this.ac.resume();
    const ac = (this.ac = new AudioContext());
    const ext = new Audio().canPlayType('audio/ogg; codecs="opus"') ? "opus" : "m4a";
    const load = async (name) => ac.decodeAudioData(await (await fetch(`${this.base}/${name}.${ext}`)).arrayBuffer());
    this.out = new GainNode(ac, { gain: 0 });
    this.out.connect(ac.destination);
    this.bus = new GainNode(ac, { gain: 1 });  // ducked under stings
    this.bus.connect(this.out);
    this.mainGain = new GainNode(ac, { gain: 1 });
    this.tenseGain = new GainNode(ac, { gain: 0 });
    this.mainGain.connect(this.bus);
    this.tenseGain.connect(this.bus);
    const [main, tense, win, lose] = await Promise.all(["main", "tense", "win", "lose"].map(load));
    this.stings = { win, lose };
    const at = ac.currentTime + 0.1;
    for (const [buf, gain] of [[main, this.mainGain], [tense, this.tenseGain]]) {
      const src = new AudioBufferSourceNode(ac, { buffer: buf, loop: true, loopStart: 0, loopEnd: LOOP_S });
      src.connect(gain);
      src.start(at);  // same start time: the layers stay sample-locked forever
    }
    this.apply();
  }

  setOn(on) { this.on = on; this.apply(); }

  apply(fade = 0.6) {
    if (!this.ac) return;
    this.out.gain.setTargetAtTime(this.on ? VOLUME : 0, this.ac.currentTime, fade / 3);
  }

  sting(name) {
    const ac = this.ac, now = ac.currentTime, buf = this.stings[name];
    const src = new AudioBufferSourceNode(ac, { buffer: buf });
    src.connect(this.out);
    src.start(now + 0.05);
    this.bus.gain.cancelScheduledValues(now);
    this.bus.gain.setTargetAtTime(name === "win" ? 0 : 0.25, now, 0.08);
    // a win ends the game: let the room breathe before the loop comes back
    this.restoreAt = now + buf.duration + (name === "win" ? 5 : 0.3);
  }

  // Call a few times a second with the firmware's table (see web_table in platform.cpp).
  update(tb, deviceMusic) {
    if (!this.ac || !this.stings) return;
    const now = this.ac.currentTime;
    this.out.gain.setTargetAtTime(this.on && !deviceMusic ? VOLUME : 0, now, 0.3);
    if (this.restoreAt && now >= this.restoreAt) {
      this.restoreAt = 0;
      this.bus.gain.setTargetAtTime(1, now, 1.2);
    }
    this.tenseGain.gain.setTargetAtTime(tension(tb), now, 1.5);
    if (!tb || !tb.started) { this.lastAlive = -1; return; }
    const alive = tb.alive;
    if (this.lastAlive > 1 && alive < this.lastAlive && tb.players >= 2) this.sting(alive <= 1 ? "win" : "lose");
    this.lastAlive = alive;
  }
}
