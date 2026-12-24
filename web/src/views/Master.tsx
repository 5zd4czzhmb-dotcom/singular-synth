import { store, useTopic } from "../state/store";
import { audio } from "../engine/audio";
import { Knob } from "../ui/Knob";
import { Choice, Pod, Row, Segments, Toggle } from "../ui/controls";
import { Iris } from "../ui/Iris";
import { Meter, Scope, Spectrum } from "../ui/art";
import { MACROS } from "../ui/macros";
export function MasterView() {
  useTopic("audio");
  return <>
    <div className="grid master">
      <Pod title="Macros" className="mandala"><Iris className="iris" />{MACROS.map((m) => <Knob key={m} id={"macro." + m} size="l" />)}</Pod>
      <div className="stack"><Pod title="Sortie"><Meter /><Row><Knob id="master.volume" size="xl" /><Knob id="master.tone" size="l" /><Knob id="master.tune" /></Row><Row><Toggle id="master.limiter" /><Segments id="master.quality" /></Row></Pod>
        <Pod title="Jeu"><Row><Choice id="voice.mode" label="Mode" /></Row><Row><Knob id="voice.voices" /><Knob id="voice.bend" /><Knob id="voice.glide" /><Knob id="voice.level" label="Amp Level" /></Row></Pod></div>
    </div>
    <div className="grid two"><Pod title="Oscilloscope"><Scope className="tall" /></Pod><Pod title="Spectre"><Spectrum className="tall" /></Pod></div>
    <Pod title="Secours"><Row><button className="soft" onClick={() => { store.setPlaying(false); audio.panic(); }}>Couper toutes les notes</button><p className="hint">Audio : {audio.mode === "worklet" ? "thread dédié" : audio.mode === "compat" ? "mode compatibilité" : "en attente du premier son"}{audio.ctx ? `, ${(audio.ctx.sampleRate / 1000).toFixed(1)} kHz` : ""}</p></Row></Pod>
  </>;
}
