#!/usr/bin/env python3
"""Small source fixes that let JUCE 9.0.x build with llvm-mingw (Linux -> Windows cross-compilation).

JUCE officially supports MSVC only on Windows; the normal Visual Studio build does NOT need this script.
Usage: patch_juce_mingw.py <path to a private copy of JUCE>
"""
import pathlib, sys

root = pathlib.Path(sys.argv[1]) / "modules"
EDITS = [
    ("juce_core/system/juce_TargetPlatform.h", '#error "MinGW is not supported. Please use an alternative compiler."', "#define JUCE_MINGW 1"),
    ("juce_core/system/juce_TargetPlatform.h", "  #ifdef _MSC_VER\n    #ifdef _WIN64", "  #if defined (_MSC_VER) || defined (__MINGW32__)\n    #ifdef _WIN64"),
    ("juce_audio_devices/native/juce_Midi_windows.cpp", "static __callback DWORD", "static DWORD"),
    ("juce_audio_formats/codecs/juce_WindowsMediaAudioFormat.cpp", "NS_E_NO_MORE_SAMPLES", "(HRESULT) 0xC00D0BCFL"),
    ("juce_graphics/native/juce_Direct2DImage_windows.cpp", "D2D1_SATURATION_PROP_SATURATION", "(UINT32) 0"),
    ("juce_graphics/native/juce_Direct2DGraphicsContext_windows.cpp", "factory->CreateCustomRenderingParams (oldParams", "static_cast<IDWriteFactory*> (&*factory)->CreateCustomRenderingParams (oldParams"),
    ("juce_graphics/native/juce_DirectX_windows.cpp", "surface->GetDevice (__uuidof (device)", "surface->GetDevice (__uuidof (IDXGIDevice)"),
    ("juce_gui_basics/native/juce_Direct2DHwndContext_windows.cpp", "chain->GetDevice (__uuidof (device)", "chain->GetDevice (__uuidof (IDXGIDevice)"),
    ("juce_gui_basics/native/juce_Direct2DHwndContext_windows.cpp", "GetBuffer (0, __uuidof (surface)", "GetBuffer (0, __uuidof (IDXGISurface)"),
    ("juce_gui_basics/native/accessibility/juce_UIATextProvider_windows.h", "CaretPosition_Unknown", "0"),
    ("juce_gui_basics/native/accessibility/juce_UIATextProvider_windows.h", "CaretPosition_EndOfLine", "1"),
    ("juce_gui_basics/native/accessibility/juce_UIATextProvider_windows.h", "CaretPosition_BeginningOfLine", "2"),
]
for rel, old, new in EDITS:
    path = root / rel
    raw = path.read_bytes().decode("utf-8")
    crlf = "\r\n" in raw
    text = raw.replace("\r\n", "\n")
    if old in text:
        text = text.replace(old, new, 1)
    elif new not in text:
        sys.exit(f"patch does not apply: {rel}: {old!r} (this script targets JUCE 9.0.x)")
    path.write_bytes((text.replace("\n", "\r\n") if crlf else text).encode("utf-8"))
print("JUCE patched for llvm-mingw")
