// The "singularity": a living iris built from a phyllotaxis spiral, reacting to level, spectrum and modulation.
import { audio } from "../engine/audio";
import { reducedMotion, useCanvas } from "./frame";
const GOLD = Math.PI * (3 - Math.sqrt(5));
export function Iris({ className }: { className?: string }) {
  const freq = new Uint8Array(2048), wave = new Uint8Array(2048), still = reducedMotion();
  let level = 0;
  const ref = useCanvas((c, w, h, t) => {
    const an = audio.running ? audio.analyser : null, cx = w / 2, cy = h / 2, R = Math.min(w, h) / 2 - 2, time = still ? 0 : t / 1000;
    if (an) { an.getByteFrequencyData(freq); an.getByteTimeDomainData(wave); } else { freq.fill(0); wave.fill(128); }
    level += (Math.max(audio.meta(0), audio.meta(1)) - level) * 0.2;
    c.globalCompositeOperation = "lighter";
    const seeds = R > 70 ? 230 : 120;
    for (let k = 6; k < seeds; k++) {
      const f = k / seeds, bin = Math.floor(2 + Math.pow(f, 2.2) * 420), e = freq[bin] / 255, r = R * (0.27 + 0.7 * Math.sqrt(f)) * (1 + 0.035 * e), a = k * GOLD + time * 0.05 * (1.5 - f), hue = 148 + f * 58 + 12 * Math.sin(time * 0.3 + f * 5);
      c.fillStyle = `hsla(${hue},88%,${56 + e * 22}%,${0.13 + e * 0.8})`;
      c.beginPath(); c.arc(cx + Math.cos(a) * r, cy + Math.sin(a) * r, (0.55 + f * 1.15 + e * 2.1) * (R / 95), 0, 7); c.fill();
    }
    // waveform wrapped around the pupil
    const r0 = R * (0.23 + level * 0.05);
    c.beginPath();
    for (let k = 0; k <= 180; k++) { const a = (k / 180) * Math.PI * 2 - Math.PI / 2, m = Math.min(1, Math.min(k, 180 - k) / 14), r = r0 + ((wave[k * 6] - 128) / 128) * R * 0.34 * m; c[k ? "lineTo" : "moveTo"](cx + Math.cos(a) * r, cy + Math.sin(a) * r); }
    c.strokeStyle = "rgba(200,255,228,.92)"; c.lineWidth = 1.3; c.stroke();
    c.globalCompositeOperation = "source-over";
    const g = c.createRadialGradient(cx, cy, 0, cx, cy, r0); g.addColorStop(0, "#0b1013"); g.addColorStop(0.8, "#10181c"); g.addColorStop(1, "rgba(16,24,28,0)"); c.fillStyle = g; c.beginPath(); c.arc(cx, cy, r0 * 0.96, 0, 7); c.fill();
  }, !still);
  return <canvas ref={ref} className={className} aria-hidden="true" />;
}
