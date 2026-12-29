import { store, useTopic } from "../state/store";
import { audio } from "../engine/audio";
import { Knob } from "../ui/Knob";
import { Icon, Pod, Row, Segments, Toggle } from "../ui/controls";
import { Correlation, Meter, Reduction, Scope, Spectrum } from "../ui/art";
import { useWide } from "../ui/frame";

const panic = () => { store.setPlaying(false); audio.panic(); };
export function MasterView() {
  useTopic("audio");
  const wide = useWide();
  const status = <p className="hint">Audio: {audio.mode === "worklet" ? "dedicated thread" : audio.mode === "compat" ? "compatibility mode" : "waiting for the first note"}{audio.ctx ? `, ${(audio.ctx.sampleRate / 1000).toFixed(1)} kHz` : ""}</p>;
  const output = <Pod title="Output" className="output" actions={<Reduction />}><Meter /><Row><Knob id="master.volume" size="xl" /><Knob id="master.tone" size="l" /><Knob id="master.tune" size="l" /></Row><Row><Toggle id="master.limiter" /><Segments id="master.quality" /></Row><Row><Toggle id="macro.steady" label="Steady macro level" /></Row></Pod>;
  const stereo = <Pod title="Stereo & Low End" className="stereo" actions={<Toggle id="fx.width.on" label="Active" />}><Correlation /><Correlation low /><Row><Knob id="fx.width.monobass" label="Mono Below" size="l" /><Knob id="fx.width.width" label="Width" size="l" /></Row></Pod>;
  const voice = <Pod title="Voice" className="voice"><Segments id="voice.mode" /><div className="even"><Knob id="voice.glide" label="Glide" size="l" title="Time to slide from one note to the next" /><Knob id="voice.voices" size="l" /><Knob id="voice.bend" label="Bend" size="l" /><Knob id="voice.level" label="Amp Level" size="l" /></div><div className="even"><Knob id="voice.pitch" /><Knob id="voice.drift" /><Knob id="voice.velsens" label="Velocity" /><Knob id="voice.accent" label="Accent" /></div></Pod>;
  const scope = <Pod title="Oscilloscope"><Scope className="tall" /></Pod>, spectrum = <Pod title="Spectrum" actions={<button className="soft" onClick={panic}><Icon name="panic" />All notes off</button>}><Spectrum className="tall" /></Pod>;
  if (wide) return <div className="rack master-rack">{output}{stereo}{voice}<div className="views">{scope}{spectrum}</div></div>;
  return <>{output}{voice}{stereo}{scope}{spectrum}{status}</>;
}
