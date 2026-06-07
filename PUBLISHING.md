# Publishing to the Godot Asset Library

How to cut a release and get **Procedural Audio** listed (and updated) on the
[Godot Asset Library](https://godotengine.org/asset-library/asset). For maintainers.

Because this is a **GDExtension**, the Asset Library can't compile anything — the commit you
submit must already contain the prebuilt binaries for every platform. The CI in
`.github/workflows/builds.yml` produces them for you.

---

## One-time prerequisites

- **Public git repo** (GitHub/GitLab/Bitbucket). The Asset Library only stores metadata; it
  downloads a zip of your repo at a specific commit.
- **A license file** in the repo. ✅ (MIT, `LICENSE`.)
- **An icon** — a small square image, reachable by raw URL. A PNG (64–128 px) renders most
  reliably; `addons/procedural_audio/icon.svg` works too.
- **A Godot account.** Register/log in at <https://godotengine.org/register> (the same account
  the Asset Library uses). You need it to submit.

---

## Step 1 — Cut a release (CI builds all platforms)

The repo root is also a demo project, so you don't want to ship the root `project.godot`,
`patcher.gd`, etc. to users. The CI solves this: on a version tag it builds every platform and
publishes a clean, **addon-only `release` branch** plus a zip on a GitHub Release.

```bash
git tag v0.1.0
git push origin v0.1.0
```

Watch the **Actions** tab. When the matrix (Windows / Linux / macOS / Web) goes green, the
`release` job will have:
- created/updated the **`release` branch** containing only `addons/procedural_audio/` (with all
  platform binaries committed) + `LICENSE` + `README.md`, and
- attached `procedural-audio-v0.1.0.zip` to a **GitHub Release**.

> First time? Pin the Web build's emscripten: set the `EM_VERSION` in the workflow to the
> version matching your target Godot release, or the browser may reject the wasm module.

Sanity-check the `release` branch on GitHub: its root should contain **only** `addons/`,
`LICENSE`, `README.md` — no demo files — and `addons/procedural_audio/bin/` should hold the
`.dll` / `.so` / `.framework` / `.wasm` files.

---

## Step 2 — Submit the asset (first time only)

1. Go to <https://godotengine.org/asset-library/asset> and **log in**.
2. Click **Submit Asset** (top right) and fill in:

   | Field | Value |
   |---|---|
   | **Title** | Procedural Audio |
   | **Description** | Short paragraph + features. BBCode is supported. Paste from the README. |
   | **Category** | *Tools* (or *Misc*) under **Addons** |
   | **License** | MIT |
   | **Godot version** | Your minimum — `4.5` (the extension's `compatibility_minimum`) |
   | **Repository host / URL** | GitHub → `https://github.com/<you>/<repo>` |
   | **Issues URL** | `https://github.com/<you>/<repo>/issues` |
   | **Icon URL** | raw URL to a square icon, e.g. `https://raw.githubusercontent.com/<you>/<repo>/release/addons/procedural_audio/icon.svg` |
   | **Version string** | `0.1.0` |
   | **Commit** | the **tip of the `release` branch** (paste its commit hash) — this is the tree users download |
   | **Download** | auto-filled from the commit for GitHub |

3. (Recommended) Add **preview images** — a screenshot of the patcher, and/or a short clip.
   Assets with previews get approved and adopted far more readily.
4. **Submit.** Status becomes *pending review*; a moderator approves it (usually days). You'll
   be notified, and it then appears in-editor under **AssetLib**.

### Why submit the `release` branch and not `main`?
Installing pulls a zip of the referenced commit and lays its files into the user's project.
`main` has the demo project at its root (`project.godot`, `patcher.gd`, …) which would spill
into the user's project. The `release` branch is **addon-only**, so it installs cleanly into
`addons/procedural_audio/`.

---

## Step 3 — Publish an update (every later version)

1. Bump the version, commit, and tag:
   ```bash
   git tag v0.2.0
   git push origin v0.2.0
   ```
   CI refreshes the `release` branch and the GitHub Release.
2. On the Asset Library, open your asset → **Edit** → submit a new version: bump the **Version
   string** and set **Commit** to the new `release` tip. Add notes if you like.
3. It goes through review again, then users see an **Update** button in-editor.

---

## Checklist before you submit

- [ ] CI matrix is green for the tag; `release` branch has binaries for all platforms.
- [ ] `release` branch root is addon-only (no demo files).
- [ ] `compatibility_minimum` in `procedural_audio.gdextension` matches the **Godot version**
      you select.
- [ ] Icon URL resolves to an image in a browser.
- [ ] README install instructions are current.
- [ ] (Web) `EM_VERSION` matches your Godot version's emscripten.

---

## Manual release (without CI)

If you ever need to do it by hand: build every platform locally
(`scons platform=… target=template_release` for windows/linux/macos/web), confirm the binaries
sit in `addons/procedural_audio/bin/`, then create a branch/commit that contains only
`addons/procedural_audio/` + `LICENSE` + `README.md` and point the Asset Library at that commit.
