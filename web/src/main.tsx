import "@fontsource/barlow/latin-400.css";
import "@fontsource/barlow/latin-500.css";
import "@fontsource/barlow/latin-600.css";
import "@fontsource/barlow-semi-condensed/latin-500.css";
import "@fontsource/barlow-semi-condensed/latin-600.css";
import "./styles/base.css";
import "./styles/controls.css";
import "./styles/views.css";
import { Component, type ReactNode } from "react";
import { createRoot } from "react-dom/client";
import { boot } from "./engine/core";
import { audio, plugin } from "./engine/audio";
import { store } from "./state/store";
import { App } from "./App";

declare const __SINGLE__: boolean;

class Guard extends Component<{ children: ReactNode }, { error: Error | null }> {
  state = { error: null as Error | null };
  static getDerivedStateFromError(error: Error) { return { error }; }
  render() { return this.state.error ? <div className="boot"><p>L'interface a rencontré une erreur : {this.state.error.message}</p><button className="primary" onClick={() => location.reload()}>Recharger</button></div> : this.props.children; }
}

const root = document.getElementById("root")!;
boot().then(async () => {
  if (plugin) { store.initFromHost(await plugin.connect()); plugin.onInit = (h) => store.initFromHost(h); document.documentElement.classList.add("in-plugin"); }
  else store.init();
  // Safari only unlocks sound at the end of a touch, and suspends it after a call or an app switch.
  for (const ev of ["pointerup", "touchend", "click", "keydown"]) addEventListener(ev, () => { if (!audio.running) audio.start().catch(() => store.say("Le son n'a pas pu démarrer dans ce navigateur.")); }, { capture: true, passive: true });
  createRoot(root).render(<Guard><App /></Guard>);
  requestAnimationFrame(() => setTimeout(() => audio.warm(), 60));
  if (!__SINGLE__ && !plugin && import.meta.env.PROD && "serviceWorker" in navigator) navigator.serviceWorker.register("./sw.js").catch(() => {});
}).catch((e) => { root.innerHTML = '<p class="boot"></p>'; root.firstElementChild!.textContent = "Le moteur audio n'a pas pu être chargé (" + (e as Error).message + "). Mets ton navigateur à jour puis recharge la page."; });
