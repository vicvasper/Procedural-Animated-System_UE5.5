# Procedural Animated System (Unreal Engine 5.5)

A UE 5.5 C++ component that builds adaptive traversal geometry at runtime. It probes the
surface below the owning actor, classifies it, and generates the spline needed to cross it:
a bridge over a gap, a staircase up a slope, or a zigzag climb up a wall.

https://github.com/user-attachments/assets/0a5915b0-21e8-4ff6-b221-1f2091bc9594

## How it works

`UCreateComponent::DetectEnvironment()` runs one downward multi-trace, reads the impact
normal, and dispatches to one of three strategies:

| Surface | Condition | Strategy |
| --- | --- | --- |
| Wall | tilt > `WallAngleThreshold` (default 80°) | `HandleWall` — zigzag climb along the wall face |
| Slope | tilt > `MaxSlopeAngle` (default 45°) | `HandleSteepSlope` — stepped ramp along the owner's facing |
| Ground / gap | otherwise | `HandleAbyss` — probes forward for the far edge, then bridges it |

Each strategy produces a point list that `GenerateSpline()` feeds into a spawned
`SplineActorClass` instance.

## Design notes

These are the decisions worth knowing before changing anything.

**No tick.** The component is driven explicitly through `DetectEnvironment()`.
`bCanEverTick` is `false`, so the component costs nothing per frame when idle. Call it from
gameplay code, a timer, or an ability — whatever matches the pacing you want.

**Angle thresholds are cached as cosines.** Classifying a surface by converting the normal's
dot product back into degrees would mean an `Acos` plus a radians conversion on every probe,
and would need explicit domain clamping because a floating-point dot product can land just
outside `[-1, 1]`. Instead `WallAngleThreshold` and `MaxSlopeAngle` are converted to cosines
once and compared against the raw dot product. Cosine decreases monotonically over
`[0°, 180°]`, so *angle above threshold* is exactly *dot below cached cosine*.

The cache is seeded in the constructor initialisation list and refreshed from `PostLoad()`
and `PostEditChangeProperty()`. Seeding it in the constructor alone is not enough: a
`UPROPERTY` can be overwritten afterwards by serialisation or by the details panel, which
would leave any instance that overrides the angles comparing against stale defaults.

**Nothing that shapes the path is hard-coded.** Every distance, count and angle used by the
three strategies is a `UPROPERTY` with a category, a clamp and a tooltip. Retuning the
component is a details-panel change, not a recompile.

**Debug drawing is opt-in and compiles out.** Probe visualisation is behind
`bDrawDebugTraces` and wrapped in `#if ENABLE_DRAW_DEBUG`, so it is absent from Shipping
builds rather than merely unused.

**Traces are tagged.** All probes carry the `ProceduralNanoBots_SurfaceProbe` tag so they can
be isolated in the collision analyzer when profiling.

## Tunable properties

All exposed on the component, grouped by category.

| Category | Property | Default | Purpose |
| --- | --- | --- | --- |
| Detection | `DetectionRange` | 1000 cm | Length of the downward probe |
| Detection | `TraceChannel` | `ECC_Visibility` | Channel all probes trace against |
| Detection | `WallAngleThreshold` | 80° | Above this, the surface is a wall |
| Detection | `MaxSlopeAngle` | 45° | Above this (and below the wall threshold), a slope |
| — | `SplineActorClass` | — | Actor spawned to carry the path; must contain a `USplineComponent` |
| Bridge | `BridgeSegmentCount` | 5 | Segments spanning the gap |
| Staircase | `SlopeStepCount` | 10 | Steps generated up a slope |
| Staircase | `SlopeStepHeight` | 50 cm | Rise per step |
| Staircase | `SlopeStepForwardDistance` | 100 cm | Forward travel per step |
| Wall Climb | `ZigzagStepCount` | 10 | Steps generated up a wall |
| Wall Climb | `ZigzagWidth` | 300 cm | Lateral offset either side of the climb axis |
| Wall Climb | `ZigzagHeightStep` | 150 cm | Rise per zigzag step |
| Gap Probe | `AbyssProbeStepDistance` | 100 cm | Forward distance between gap probes |
| Gap Probe | `AbyssProbeDepth` | 500 cm | Downward reach of each gap probe |
| Gap Probe | `MaxAbyssProbeSteps` | 20 | Probe budget; caps both search distance and trace cost |
| Debug | `bDrawDebugTraces` | true | Draw every probe |
| Debug | `DebugDrawDuration` | 5 s | Probe line lifetime |
| Debug | `DebugDrawThickness` | 1 | Probe line thickness |

Worst-case cost of one `DetectEnvironment()` call is `1 + MaxAbyssProbeSteps` traces.

## Getting started

1. Unreal Engine 5.5.
2. Clone, generate project files, open `ProceduralNanoBots.uproject` and build.
3. Add `CreateComponent` to an actor.
4. Assign **SplineActorClass** to a Blueprint containing a `USplineComponent`. Generation is
   skipped with a warning if this is unset.
5. Call `DetectEnvironment()` from Blueprint or C++.

## Repository layout

```
Source/ProceduralNanoBots/
  Public/CreateComponent.h     component interface and tunables
  Private/CreateComponent.cpp  detection, strategies, spline generation, tracing
  ProceduralNanoBots.h/.cpp    module entry point and LogProceduralNanoBots category
  ProceduralNanoBots.Build.cs  module dependencies
```

## Known limitations

- Slope and gap strategies advance along the owner's forward vector; they do not follow the
  actual slope gradient or the gap's true orientation.
- The generated spline is geometry-free — meshes or instanced geometry along the spline are
  the consuming actor's responsibility.
- No path is cached or reused; each call spawns a new spline actor.

## Next steps

- Mesh instancing along the generated splines.
- Drive slope and gap direction from the surface gradient rather than the owner's facing.
- Pool and reuse spline actors instead of spawning per call.
