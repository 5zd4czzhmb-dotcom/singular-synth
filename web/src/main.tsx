import "@fontsource/barlow/latin-400.css";
import "@fontsource/barlow/latin-500.css";
import "@fontsource/barlow/latin-600.css";
import "@fontsource/barlow-semi-condensed/latin-500.css";
import "@fontsource/barlow-semi-condensed/latin-600.css";
import "./styles/base.css";
import "./styles/controls.css";
import "./styles/views.css";
import "./styles/desktop.css";
import "./styles/psyche.css";
import "./styles/wavetable.css";
import "./styles/landscape.css";
import "./styles/bone.css";
import { Component, type ReactNode } from "react";
import { createRoot } from "react-dom/client";
import { boot } from "./engine/core";
import { audio, plugin } from "./engine/audio";
import { store } from "./state/store";
import { App } from "./App";
import { installMenu } from "./ui/menu";

declare const __SINGLE__: boolean;

class Guard extends Component<{ children: ReactNode }, { error: Error | null }> {
  state = { error: null as Error | null };
  static getDerivedStateFromError(error: Error) { return { error }; }
  render() { return this.state.error ? <div className="boot"><p>The interface hit an error: {this.state.error.message}</p><button className="primary" onClick={() => location.reload()}>Reload</button></div> : this.props.children; }
}

const root = document.getElementById("root")!;
boot().then(async () => {
  if (plugin) { store.initFromHost(await plugin.connect()); plugin.onInit = (h) => store.initFromHost(h); document.documentElement.classList.add("in-plugin"); }
  else store.init();
  // Safari only unlocks sound at the end of a touch, and suspends it after a call or an app switch.
  for (const ev of ["pointerup", "touchend", "click", "keydown"]) addEventListener(ev, () => { if (!audio.running) audio.start().catch(() => store.say("Sound could not start in this browser.")); }, { capture: true, passive: true });
  // a file dropped beside a target must not replace the page
  for (const ev of ["dragover", "drop"]) addEventListener(ev, (e) => { if ((e as DragEvent).dataTransfer?.types.includes("Files")) e.preventDefault(); });
  // on Android a long press would open the browser's menu over a held knob or key
  installMenu();
  if (plugin) {
    // after a click, the computer keyboard belongs to the host again, unless something is being typed or chosen
    const back = () => setTimeout(() => { const a = document.activeElement; if (document.querySelector(".sheet, .menu") || (a && /INPUT|SELECT|TEXTAREA/.test(a.tagName) && (a as HTMLInputElement).type !== "range")) return; plugin!.releaseFocus(); }, 30);
    addEventListener("pointerup", back, true); addEventListener("focusout", back, true); addEventListener("change", (e) => { if ((e.target as HTMLElement).tagName === "SELECT") { (e.target as HTMLElement).blur(); back(); } }, true);
    plugin.onUpdate = (u) => store.setUpdate(u); setTimeout(() => plugin!.update("check"), 1500);
  }
  addEventListener("beforeinstallprompt", (e) => { e.preventDefault(); store.setInstall(() => (e as any).prompt()); });
  addEventListener("appinstalled", () => store.setInstall(null));
  createRoot(root).render(<Guard><App /></Guard>);
  requestAnimationFrame(() => setTimeout(() => audio.warm(), 60));
  if (!__SINGLE__ && !plugin && import.meta.env.PROD && "serviceWorker" in navigator) navigator.serviceWorker.register("./sw.js").catch(() => {});
}).catch((e) => { root.innerHTML = '<p class="boot"></p>'; root.firstElementChild!.textContent = "The audio engine could not be loaded (" + (e as Error).message + "). Update your browser, then reload the page."; });
