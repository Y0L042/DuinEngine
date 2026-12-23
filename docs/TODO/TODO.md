# TODO list

## How to read the graph

- `A --> B` means **A needs B first**. Root goals sit at the top and their dependencies hang below them.
- Shapes:
  - `([Root])` stadium: a root goal, the thing you actually set out to do
  - `[Feature]` rectangle: a feature you have to build along the way
  - `{{Problem}}` hexagon: a bug or problem you have to fix along the way
- Status (colour): `:::todo` grey, `:::doing` yellow, `:::done` green
- A node with no outgoing arrows that is not `done` can be worked on now.
- When a root and everything under it is `done`, move the root to **Done** below and delete its subtree from the graph.

## Graph

```mermaid
flowchart TD
    classDef todo fill:#e8e8e8,stroke:#888,color:#000
    classDef doing fill:#ffe9a8,stroke:#c9a000,color:#000
    classDef done fill:#c8f0c8,stroke:#3a3,color:#000

    importPopup(["Editor · Object Import popup window"]):::todo

    meshWindow(["Editor · CollisionMesh creation window"]):::todo
    meshStore["Engine · Store/import collision meshes"]:::todo
    meshWindow --> meshStore

    signals(["Engine · Signals register/deregister only at end of physics frame"]):::todo

    msg(["Engine · System Messaging observer pattern to decouple core files"]):::todo
    depmap["Engine · Header dependency mapper + visualizer"]:::todo
    msg --> depmap

    sysinfoLog(["Engine · Every log (app/game run, tests, perf logging) starts with a full system info header"]):::todo
    sysinfoCollect["Engine · System info collector: CPU model, physical/logical cores, base/boost clock, hyperthreading/SMT, cache sizes; RAM size, speed, channels; storage drives, type (NVMe/SSD/HDD), capacity, free space; GPU, VRAM, driver; OS version"]:::todo
    sysinfoAppLog["Engine · Write header at start of app/game run logs"]:::todo
    sysinfoTestLog["Engine · Write header at start of test run logs"]:::todo
    sysinfoPerfLog["Engine · Write header at start of performance/benchmark logs"]:::todo
    sysinfoLog --> sysinfoAppLog
    sysinfoLog --> sysinfoTestLog
    sysinfoLog --> sysinfoPerfLog
    sysinfoAppLog --> sysinfoCollect
    sysinfoTestLog --> sysinfoCollect
    sysinfoPerfLog --> sysinfoCollect

    packedScene(["Engine · Rework PackedScene serialisation/deserialisation"]):::todo

    tomlRework(["Engine · Rename ConfigValue (TOML) to TOML and use Optional/Expected"]):::todo

    jsonRename(["Engine · Find better name for JSONValue"]):::todo

    entityIterRename(["Engine · Rename Entity.ForEachTarget() and Entity.ForEachComponent() to Entity.IterateXXX()"]):::todo
```

## Done

- [x] #Engine | 2026-10-26 16:36:48 | Added C++ multiwindow functionality
- [x] #Engine | 2026-10-26 16:35:27 | Add Daslang scripting for multiwindow functionality


## Roadmap




## Cool Ideas




## Shelved




---
Tags:
- #Engine
- #Editor
- #DuinFPSDaslang
---
