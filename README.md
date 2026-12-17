# XEV - Xarlie's Express Visualization
A Graphics Engine for Building Games, Visualizations, and Interactive Arts.

```
Licensed under Apache 2.0
Copyright © Nguyen Minh Hieu, 2026
```

AI Usage Disclosure: AI is strictly used for research and debug.
ALL code are designed and ultimately written and maintained by Minh Hieu "Charlie".

1. Installation

You can build the example app with:
```
git clone --recursive git@gitlab.com:hieuristics/xev.git
cmake -B build -DMAKE_DEMO=ON && cmake --build build -j8 && ./build/demo/bin/demo
```
And you should see the following image

![Demo Image](demo.png)

2. Features

 - headless renderering
 - clustered forward renderer
 - bindless descriptor set, dynamic rendering
 - virtual file system support archival format, loose files, etc.
 - fast intermediate mode UI layout system
 - support animations, physics
 - support multi-threading
 - support networking, multiplayer

3. Note
 - Local object frame uses right-handed RDF system (+x - Right, +y - Down, +z - Front).

# Citation

```
@misc{nanobind,
   author = {Wenzel Jakob},
   year = {2022},
   note = {https://github.com/wjakob/nanobind},
   title = {nanobind: tiny and efficient C++/Python bindings}
}
```
