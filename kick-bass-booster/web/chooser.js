// ---------------------------------------------------------------- choosing a sound on the main page: one menu for the kick, one for the bass, one for ready-made pairs
// It opens in the middle, next to the sound it changes: styles on the left, the sounds of that style on the right. A touch loads the sound and plays it; the other half stays as it is.
const chooser = { kind: "", style: "", words: "", key: "" };
/** The style a half of the sound comes from: the kick and the bass can come from two styles. */
const styleOfHalf = (kind) => { const s = nowIn(kind)?.style; return styleInfo(s) ? s : styleNow(); };
function openChooser(kind) {
  if (!kind || chooser.kind === kind) return closeChooser(); if (creating) openCreate(false); const now = nowIn(kind); chooser.kind = kind; chooser.words = $("#chwords").value = ""; chooser.style = now && styleInfo(now.style) ? now.style : styleNow(); $("#chooser").hidden = false; showChooser(true);
}
function closeChooser() { if (!chooser.kind) return; chooser.kind = ""; $("#chooser").hidden = true; showChooser(); }
function chooserList() {
  const all = bank(chooser.kind), words = chooser.words.toLowerCase().split(/\s+/).filter(Boolean);
  if (words.length) return shelved(all.filter((p) => { const text = [p.name, p.style, styleLabel(p.style), p.category, FORCES[p.force], ...p.tags].join(" ").toLowerCase(); return words.every((w) => text.includes(w)); }));
  return chooser.style === "*" ? all.filter((p) => library.favourites.includes(p.id)) : all.filter((p) => p.style === chooser.style);
}
/** Loads it, and lets it be heard: in the loop when it plays, once when it does not. */
function choose1(p) {
  loadPreset(p); if (playing) return; const mute = (k) => get(k === "kick" ? "m_kmute" : "m_bmute");
  if (p.kind !== "bass" && !mute("kick")) hit("kick"); if (p.kind === "bass" && !mute("bass")) hit("bass"); if (p.kind === "pair" && !mute("bass")) setTimeout(() => playing || hit("bass"), 30000 / bpm);
}
function showChooser(toNow = false) {
  const kind = chooser.kind; for (const b of $$("[data-choose]")) b.setAttribute("aria-expanded", b.dataset.choose === kind); $("#main").dataset.choosing = kind; if (!kind) return;
  const key = [kind, chooser.style, chooser.words, names.kick, names.bass, names.pair, library.favourites.join(), library.presets.length].join("|"); if (key === chooser.key && !toNow) return; chooser.key = key;      // turning a knob or automation leaves the list alone
  const half = kind !== "pair", other = kind === "kick" ? "bass" : "kick", now = nowIn(kind), all = bank(kind), list = chooserList(), box = $("#chlist"), top = box.scrollTop, held = box.contains(document.activeElement) && document.activeElement.className; $("#chooser").dataset.kind = kind;
  $("#chtitle").textContent = half ? `${kind.toUpperCase()} PRESETS` : "READY-MADE PAIRS"; $("#chkeep").textContent = ONLY ? "Your loop stays, on the same note" : half ? `The ${other} stays: ${names[other]}` : "Changes the kick, the bass and the rhythm"; $("#chwords").placeholder = half ? `Search every ${kind}` : "Search every pair";
  const shelf = (id, label, n) => { const b = el("button", "", undefined, () => { chooser.style = id; chooser.words = $("#chwords").value = ""; showChooser(true); }); b.append(el("b", "", label), el("i", "", String(n))); b.dataset.v = id; b.setAttribute("aria-pressed", !chooser.words.trim() && chooser.style === id); b.classList.toggle("here", now?.style === id); return b; };
  $("#chstyles").replaceChildren(...styles().map((s) => shelf(s, styleLabel(s), all.filter((p) => p.style === s).length)), shelf("*", "Favourites", all.filter((p) => library.favourites.includes(p.id)).length));
  let last = ""; const mixed = !!chooser.words.trim() || chooser.style === "*";
  box.replaceChildren(...list.flatMap((p) => {
    const row = el("div", "choice"), loved = library.favourites.includes(p.id), b = el("button", "take", undefined, () => choose1(p)), star = el("button", "star", "", () => store("favourite", p.id, !library.favourites.includes(p.id))); star.innerHTML = STAR; star.setAttribute("aria-label", `Favourite ${p.name}`); star.setAttribute("aria-pressed", loved);
    b.append(el("b", "", p.name), el("small", "", [FORCES[p.force], ...p.tags.filter((t) => t !== "DEPRECATED_KEEP")].slice(0, 3).join(", "))); b.setAttribute("aria-current", p === now); row.classList.toggle("now", p === now); row.append(b, star); if (!mixed || p.style === last) return [row]; last = p.style; return [el("h3", "", styleLabel(p.style)), row];
  })); if (!list.length) box.append(el("p", "empty", chooser.words.trim() ? "Nothing matches this search." : chooser.style === "*" ? "Touch the star of a sound to find it here." : "No sound of this style yet."));
  const row = toNow && $(".now", box); box.scrollTop = row ? row.offsetTop - (box.clientHeight - row.offsetHeight) / 2 : toNow ? 0 : top; if (held) $(`.now .${held}`, box)?.focus({ preventScroll: true });
  if (toNow) { const s = $("#chstyles [aria-pressed=true]"), line = $("#chstyles"); if (s) line.scrollLeft = s.offsetLeft - (line.clientWidth - s.offsetWidth) / 2; }
}
function buildChooser() {
  for (const b of $$("[data-choose]")) b.onclick = () => openChooser(b.dataset.choose); $("#chclose").onclick = closeChooser; $("#chwords").oninput = (e) => { chooser.words = e.target.value; showChooser(true); }; $("#chall").onclick = () => { const k = chooser.kind; closeChooser(); browse(k); };
  addEventListener("pointerdown", (e) => { if (chooser.kind && !e.target.closest("#chooser, [data-choose], .arrow, .trio, header, #note, #update, .sheet, [data-draw=sequencer], .altar")) closeChooser(); });
  // the arrows walk down the list, Escape closes it
  $("#chooser").onkeydown = (e) => { if (e.key === "Escape") { e.stopPropagation(); const k = chooser.kind; closeChooser(); return $(`[data-choose=${k}]`).focus(); } const d = { ArrowDown: 1, ArrowUp: -1 }[e.key], list = chooserList(); if (!d || !list.length) { if (e.target.id === "chwords") e.stopPropagation(); return; } e.preventDefault(); e.stopPropagation(); const at = list.indexOf(nowIn(chooser.kind)); choose1(list[at < 0 ? 0 : Math.min(list.length - 1, Math.max(0, at + d))]); showChooser(true); };
  for (const b of $$("[data-power]")) { const i = index[b.dataset.power]; b.dataset.p = i; b.onclick = () => { remember(P[i].name); set(i, 1 - state[i]); endEdit(); }; }
}
function showPower() { for (const b of $$("[data-power]")) { const on = !get(b.dataset.power), what = b.dataset.power === "m_kmute" ? "kick" : "bass"; b.setAttribute("aria-pressed", on); b.title = on ? `The ${what} plays. Touch to silence it` : `The ${what} is silent. Touch to hear it`; b.setAttribute("aria-label", `${what} on`); $("em", b).textContent = on ? "On" : "Off"; b.closest("article").classList.toggle("off", !on); } }
