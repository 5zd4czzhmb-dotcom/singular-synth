import { defineConfig } from "vite";
import react from "@vitejs/plugin-react";
import { viteSingleFile } from "vite-plugin-singlefile";
import { readFileSync, writeFileSync } from "node:fs";

// SINGLE=1 produces one self-contained HTML file (engine, fonts and presets inlined).
const single = !!process.env.SINGLE;
const links = '<link rel="manifest" href="./manifest.webmanifest" />\n<link rel="apple-touch-icon" href="./icon-180.png" />\n<link rel="icon" type="image/png" href="./icon-192.png" />';
const search = '<meta name="claude:search" content="SINGULAR est un synthétiseur Forest et Darkpsy jouable dans le navigateur, sur téléphone et ordinateur. On joue au clavier, on tourne des boutons, on dessine des wavetables et des séquences de basse de 16 pas, avec filtres, modulation, effets et 101 presets. Interface anthracite et vert bioluminescent avec un crâne biomécanique. Synthé virtuel, psytrance, instrument de musique." />';
const pwa = { name: "pwa-links", transformIndexHtml: (html: string) => html.replace("<!--pwa-->", single ? search : links) };
// The plugin's web views do not all honour a declared charset for pages served by the plugin, so the single file is plain ASCII.
const ascii = { name: "ascii", enforce: "post" as const, closeBundle() {
  const f = "dist-single/index.html", hex = (c: string) => c.charCodeAt(0).toString(16).padStart(4, "0");
  writeFileSync(f, readFileSync(f, "utf8").replace(/(<script[^>]*>)([\s\S]*?)(<\/script>)/g, (_, a, code, z) => a + code.replace(/[^\x00-\x7f]/g, (c: string) => "\\u" + hex(c)) + z).replace(/[^\x00-\x7f]/gu, (c) => "&#" + c.codePointAt(0) + ";"));
} };
export default defineConfig({
  base: "./",
  plugins: [react(), pwa, ...(single ? [viteSingleFile(), ascii] : [])],
  define: { __SINGLE__: JSON.stringify(single) },
  server: { fs: { allow: [".."] } },
  publicDir: single ? false : "public",
  build: { target: "es2022", outDir: single ? "dist-single" : "dist", assetsInlineLimit: single ? 1e8 : 2048, chunkSizeWarningLimit: 4000 },
});
