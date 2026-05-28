# Projeto CM

Multimedia Computing class project — interactive bubble gallery with face-driven navigation, gesture detection, visual feature extraction, and spatial reorganization.

## Setup

This project depends on [openFrameworks v0.12.1 (VS x64)](https://openframeworks.cc/download/).
The folder **must** be placed inside the OF installation at the correct depth:

```
of_v0.12.1_vs_64_release/
  apps/
    myApps/
      Projeto_CM/   ← clone here
```

If placed anywhere else, Visual Studio will fail to find OF headers (ofMath.h, ofMain.h, etc.) because the project file uses relative paths to reach the OF root.

## Addons required

Both are included with openFrameworks — no separate installation needed:

- `ofxOpenCv`
- `ofxCv`

## Media files

Place your own images (jpg, png) and videos (mp4, mov) inside `bin/data/multimedia/`.
Metadata is extracted automatically on first run and cached as XML in `bin/data/metadata/`.

## Building

Open `Projeto_CM.sln` in Visual Studio 2022, select **Debug | x64**, and build.
