// Tiny synthesized sound effects (no audio assets): answer pop,
// departure-melody-style chime, hit fanfare, miss tone.

let ctx: AudioContext | null = null;
let enabled = typeof localStorage !== "undefined" && localStorage.getItem("moyori-sound") !== "off";

export function soundEnabled(): boolean {
  return enabled;
}

export function setSoundEnabled(on: boolean): void {
  enabled = on;
  try {
    localStorage.setItem("moyori-sound", on ? "on" : "off");
  } catch {
    // storage unavailable; keep in-memory setting
  }
}

function ac(): AudioContext | null {
  if (!enabled) return null;
  try {
    if (!ctx) ctx = new AudioContext();
    if (ctx.state === "suspended") void ctx.resume();
    return ctx;
  } catch {
    return null;
  }
}

function tone(freq: number, start: number, dur: number, type: OscillatorType = "sine", gain = 0.12) {
  const c = ac();
  if (!c) return;
  const osc = c.createOscillator();
  const g = c.createGain();
  const t = c.currentTime + start;
  osc.type = type;
  osc.frequency.value = freq;
  g.gain.setValueAtTime(0, t);
  g.gain.linearRampToValueAtTime(gain, t + 0.015);
  g.gain.exponentialRampToValueAtTime(0.0001, t + dur);
  osc.connect(g).connect(c.destination);
  osc.start(t);
  osc.stop(t + dur + 0.05);
}

export function playPop(): void {
  tone(620, 0, 0.12, "triangle", 0.07);
}

export function playChime(): void {
  // Departure-melody-ish two-note chime (original phrase).
  const notes = [659.25, 523.25, 587.33, 783.99];
  notes.forEach((f, i) => {
    tone(f, i * 0.16, 0.5, "sine", 0.11);
    tone(f * 2, i * 0.16, 0.3, "sine", 0.03);
  });
}

export function playHit(): void {
  const notes = [523.25, 659.25, 783.99, 1046.5];
  notes.forEach((f, i) => tone(f, i * 0.13, 0.6, "triangle", 0.12));
  tone(1318.5, 0.55, 0.9, "sine", 0.1);
}

export function playMiss(): void {
  tone(392, 0, 0.35, "triangle", 0.09);
  tone(329.63, 0.22, 0.5, "triangle", 0.09);
}
