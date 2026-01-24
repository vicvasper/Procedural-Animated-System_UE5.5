# Procedural Animated System (Unreal Engine 5.5)

A UE5.5 C++ prototype that builds adaptive geometry at runtime. Using line traces and spline generation, it detects terrain ahead of the player and spawns procedural bridges, zigzag ladders for walls, or step-like ramps for steep slopes. All logic lives in a single, Blueprint-exposed component that you can drop onto any actor.

https://github.com/user-attachments/assets/0a5915b0-21e8-4ff6-b221-1f2091bc9594

## Key Capabilities
- **Environment-aware detection**: Casts traces from the owning actor to understand ground, walls (>80°), and steep slopes (>MaxSlopeAngle).
- **Procedural splines**: Generates bridge splines across gaps, zigzag splines to climb walls, and incremental step splines on inclines.
- **Runtime spawning**: Instantiates a Blueprint-configurable `SplineActorClass` and populates its `USplineComponent` with calculated points.
- **Animation-ready data**: Stores animated spline points and timers to support smooth runtime adjustments (see `AnimatedSplines`/`AnimationTimers`).
- **Tunable settings**: Detection range, zigzag width/height step, maximum slope angle, animation duration, and spline actor class are all editable from the editor.

## Tech Stack
- Unreal Engine 5.5
- C++17 (Unreal toolchain)
- PCG module dependency enabled in the game module (`Core`, `Engine`, `PCG`)

## Component Overview
- **`UCreateComponent`** (`Source/ProceduralNanoBots/Public/CreateComponent.h`):
  - `DetectEnvironment()` decides whether to build a bridge, zigzag, or ramp based on surface normals.
  - `HandleAbyss`, `HandleWall`, `HandleSteepSlope` compute spline points for gaps, walls, and slopes.
  - `GenerateSpline` spawns the configured spline actor and feeds it world-space spline points.
  - `PerformLineTrace`, `CalculateAverageNormal`, `FindAbyssEnd` support detection.
  - Animation support via `AnimatedSplines` / `AnimationTimers` (duration configurable).

## Getting Started
1. **Prerequisites**
   - Unreal Engine 5.5 installed.
   - PCG module enabled (already listed in `ProceduralNanoBots.Build.cs`).
2. **Open the project**
   - Clone the repo.
   - Generate project files (e.g., "Generate Visual Studio project files").
   - Open `Procedural-Animated-System_UE5.5.uproject` in Unreal and build.
3. **Add the procedural component**
   - Create or select an actor (e.g., a character or pawn).
   - Add the `CreateComponent` (Blueprint spawnable) to the actor.
   - Assign a Blueprint class to **SplineActorClass** that contains a `USplineComponent`.
4. **Trigger generation**
   - Call `DetectEnvironment()` from Blueprint or C++ (e.g., on `Tick` or on demand).
   - Tweak exposed properties in the Details panel:
     - `DetectionRange`, `ZigzagWidth`, `ZigzagHeightStep`, `MaxSlopeAngle`, `AnimationDuration`.

## Usage Notes
- Bridges are built by line-tracing forward until ground is found, then lerping points to span the gap.
- Walls trigger a zigzag spline that alternates left/right steps upward.
- Steep slopes generate incremental steps aligned with the actor's forward vector.
- Debug lines are drawn for traces (`DrawDebugLine`) to help visualize detection.

## Repository Layout
- `Source/ProceduralNanoBots/`
  - `Public/` – `CreateComponent.h` (component interface, tunables, animation data).
  - `Private/` – `CreateComponent.cpp` (detection logic, spline generation, tracing, animation hooks).
  - `ProceduralNanoBots.Build.cs` – module dependencies (Core, Engine, PCG).


