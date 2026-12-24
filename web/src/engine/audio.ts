// The audio side of the application: Web Audio in a browser, the native engine inside the plugin.
import { AudioHost } from "./host";
import { PluginHost, inPlugin } from "./plugin";
export const plugin = inPlugin ? new PluginHost() : null;
export const audio: AudioHost = plugin ?? new AudioHost();
