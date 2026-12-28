<p align="center">
  <a href="https://github.com/eziapp-org/core" target="_blank">
    <img width="180" src="https://eziapp.dev/ezi-logo.svg" alt="EziApp logo">
  </a>
</p>

<br/>

<p align="center">
  <img src="https://img.shields.io/github/license/eziapp-org/core" alt="license">
  <img src="https://img.shields.io/npm/v/@eziapp-org/builder" alt="npm version">
  <img src="https://img.shields.io/badge/EziApp-not--stable-red" alt="unstable">
  <img src="https://img.shields.io/npm/dm/@eziapp-org/builder" alt="npm downloads">
  <img src="https://img.shields.io/badge/Platform-Windows-blue" alt="platform">
</p>

<br/>

# ⚙️ eziapp-core

- ⚡ **Instant Feedback** — Vite cold start & HMR, changes show immediately.
- 🧩 **Native API Calls** — Typed windows, tray, shortcuts and user-selected files.
- 🎨 **Native Look** — Supports mica, acrylic, OS‑style windows.
- 🛠️ **One‑Command Build** — Develop with Vite and distribute a per-user Windows x64 MSI.
- 📦 **Lightweight** — Compressed resources embedded into the installed application.
- 🔐 **Permissions** — Session prompts and separate WebView2 profiles. Not an OS sandbox.

## 🚀 Quick Start

The MSI workflow requires matching local builds; see the Builder README before testing an unpublished version.

```bat
cd ..\eziapp-builder
npm run example -- release
```

Published CLI (may still use the previous format):

```bash
npm create eziapp@latest
cd eziapp-project
npm install
npm run dev
npm run build
```

## 📚 EziApp Components

- [**Docs**](https://github.com/eziapp-org/document) — Documentation for EziApp
- [**Create**](https://github.com/eziapp-org/create) — Project scaffolding tool
- [**Builder**](https://github.com/eziapp-org/builder) — Windows MSI packager
- [**Bridge**](https://github.com/eziapp-org/bridge) — JavaScript bridge for native APIs
- [**Core**](https://github.com/eziapp-org/core) — Core runtime and utilities

## 🔗 Dependencies

- [**WebView2**](https://learn.microsoft.com/en-us/microsoft-edge/webview2/) — Modern Edge (Chromium) webview for native UI.
- [**nlohmann_json**](https://github.com/nlohmann/json) — C++ JSON library for config & data.
- [**Zstandard**](https://facebook.github.io/zstd/) — Fast compression for packaging.

## 📄 License
This project is licensed under the [MIT License](LICENSE).
