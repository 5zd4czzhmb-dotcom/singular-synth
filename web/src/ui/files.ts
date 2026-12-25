// Saving files differs between a normal site, an iPhone and an embedded page.
import { plugin } from "../engine/audio";
import { store } from "../state/store";
export async function saveFile(name: string, text: string) {
  if (plugin) { plugin.exportFile(name, text); return; }
  const claude = (window as any).claude;
  if (claude?.use) {
    const d = await claude.use("downloads").catch(() => null);
    if (d) { try { await d.save({ filename: name, data: text }); } catch { store.say("Export cancelled."); } return; }
    try { await navigator.clipboard.writeText(text); store.say("Preset copied. Paste it into a file or into Import."); } catch { store.say("Export is not available in this view."); }
    return;
  }
  const file = new File([text], name, { type: "application/json" });
  if (matchMedia("(pointer: coarse)").matches && navigator.canShare?.({ files: [file] })) { try { await navigator.share({ files: [file] }); return; } catch (e) { if ((e as Error).name === "AbortError") return; } }
  const a = document.createElement("a"); a.href = URL.createObjectURL(file); a.download = name; a.click(); setTimeout(() => URL.revokeObjectURL(a.href), 5000);
}
