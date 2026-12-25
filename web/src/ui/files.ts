// Saving files differs between a normal site, an iPhone and an embedded page.
import { plugin } from "../engine/audio";
import { store } from "../state/store";
export async function saveFile(name: string, content: string | Uint8Array, type = "application/json") {
  const binary = typeof content !== "string", data = binary ? new Blob([content as Uint8Array<ArrayBuffer>], { type }) : content;
  if (plugin) { if (binary) { let s = ""; for (let i = 0; i < content.length; i += 4096) s += String.fromCharCode(...content.subarray(i, i + 4096)); plugin.exportFile(name, btoa(s), true); } else plugin.exportFile(name, content); return; }
  const claude = (window as any).claude;
  if (claude?.use) {
    const d = await claude.use("downloads").catch(() => null);
    if (d) { try { await d.save({ filename: name, data }); } catch { store.say("Export cancelled."); } return; }
    if (binary) { store.say("Export is not available in this view."); return; }
    try { await navigator.clipboard.writeText(content); store.say("Preset copied. Paste it into a file or into Import."); } catch { store.say("Export is not available in this view."); }
    return;
  }
  const file = new File([data], name, { type });
  if (matchMedia("(pointer: coarse)").matches && navigator.canShare?.({ files: [file] })) { try { await navigator.share({ files: [file] }); return; } catch (e) { if ((e as Error).name === "AbortError") return; } }
  const a = document.createElement("a"); a.href = URL.createObjectURL(file); a.download = name; a.click(); setTimeout(() => URL.revokeObjectURL(a.href), 5000);
}
