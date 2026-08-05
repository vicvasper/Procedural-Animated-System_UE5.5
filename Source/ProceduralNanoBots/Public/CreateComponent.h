// Copyright (c) Victor Rivas Perez. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/EngineTypes.h"

#include "CreateComponent.generated.h"

struct FHitResult;

/**
 * Builds a procedural traversal path in front of the owning actor, chosen from the surface
 * found directly beneath it: a flat bridge across a gap, a staircase up a slope, or a zigzag
 * climb up a wall. The resulting path is handed to a spawned spline actor.
 *
 * The component holds no state between calls - DetectEnvironment() is a self-contained
 * query-and-build pass - so it is cheap to drive from gameplay code, a timer or an ability.
 *
 * Every distance, count and angle the strategies rely on is exposed as a property. Nothing
 * that affects the shape of the generated path is hard-coded, so the component can be retuned
 * per-actor from the details panel or from Blueprint without a recompile.
 */
UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class PROCEDURALNANOBOTS_API UCreateComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UCreateComponent();

	/**
	 * Probes the surface below the owner and generates the spline needed to traverse it.
	 * Costs one downward multi-trace plus, when a gap is detected, up to MaxAbyssProbeSteps
	 * follow-up traces to locate the far edge.
	 */
	UFUNCTION(BlueprintCallable, Category = "Procedural Path")
	void DetectEnvironment();

	//~ Begin UObject interface
	virtual void PostLoad() override;
#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif
	//~ End UObject interface

protected:
	// -- Detection ---------------------------------------------------------------------

	/** Length of the downward probe used to find the surface under the owner. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Procedural Path|Detection",
		meta = (ClampMin = "1.0", UIMin = "100.0", UIMax = "5000.0", Units = "cm"))
	float DetectionRange;

	/** Collision channel every probe issued by this component traces against. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Procedural Path|Detection")
	TEnumAsByte<ECollisionChannel> TraceChannel;

	/**
	 * Surfaces tilted further than this from horizontal are treated as walls and climbed.
	 * Keep above MaxSlopeAngle: the two thresholds are tested in order, so a wall threshold
	 * at or below the slope threshold makes the staircase strategy unreachable.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Procedural Path|Detection",
		meta = (ClampMin = "0.0", ClampMax = "90.0", Units = "deg"))
	float WallAngleThreshold;

	/** Surfaces between this angle and WallAngleThreshold are treated as slopes and stepped over. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Procedural Path|Detection",
		meta = (ClampMin = "0.0", ClampMax = "90.0", Units = "deg"))
	float MaxSlopeAngle;

	/**
	 * Actor spawned to carry the generated path. Must contain a USplineComponent.
	 * Seeded in the constructor from a convenience default when that asset exists, but
	 * intended to be set explicitly per-actor; generation is skipped when unset.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Procedural Path")
	TSubclassOf<AActor> SplineActorClass;

	// -- Bridge (flat ground / gap) ----------------------------------------------------

	/**
	 * Number of segments the bridge is divided into. Higher values follow the gap more
	 * closely at the cost of more spline points; the spline itself is generated with
	 * SegmentCount + 1 points.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Procedural Path|Bridge",
		meta = (ClampMin = "1", UIMin = "1", UIMax = "32"))
	int32 BridgeSegmentCount;

	// -- Staircase (steep slope) -------------------------------------------------------

	/** Number of steps generated when climbing a slope. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Procedural Path|Staircase",
		meta = (ClampMin = "1", UIMin = "1", UIMax = "64"))
	int32 SlopeStepCount;

	/** Vertical rise added per staircase step. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Procedural Path|Staircase",
		meta = (ClampMin = "0.0", Units = "cm"))
	float SlopeStepHeight;

	/** Forward travel added per staircase step, along the owner's facing direction. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Procedural Path|Staircase",
		meta = (ClampMin = "0.0", Units = "cm"))
	float SlopeStepForwardDistance;

	// -- Wall climb --------------------------------------------------------------------

	/** Number of alternating steps generated when climbing a wall. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Procedural Path|Wall Climb",
		meta = (ClampMin = "1", UIMin = "1", UIMax = "64"))
	int32 ZigzagStepCount;

	/** Lateral offset applied either side of the climb axis on alternating steps. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Procedural Path|Wall Climb",
		meta = (ClampMin = "0.0", Units = "cm"))
	float ZigzagWidth;

	/** Vertical rise added per zigzag step. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Procedural Path|Wall Climb",
		meta = (ClampMin = "0.0", Units = "cm"))
	float ZigzagHeightStep;

	// -- Gap probing -------------------------------------------------------------------

	/** Forward distance advanced between successive probes when searching for the far edge of a gap. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Procedural Path|Gap Probe",
		meta = (ClampMin = "1.0", Units = "cm"))
	float AbyssProbeStepDistance;

	/** How far down each gap probe reaches before it is considered a miss. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Procedural Path|Gap Probe",
		meta = (ClampMin = "1.0", Units = "cm"))
	float AbyssProbeDepth;

	/**
	 * Upper bound on gap probes per call. Together with AbyssProbeStepDistance this caps how
	 * far ahead a gap is searched, and bounds the trace cost of a single DetectEnvironment().
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Procedural Path|Gap Probe",
		meta = (ClampMin = "1", UIMin = "1", UIMax = "128"))
	int32 MaxAbyssProbeSteps;

	// -- Debug -------------------------------------------------------------------------

	/** Draws every probe issued by this component. Compiled out entirely in Shipping. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Procedural Path|Debug")
	bool bDrawDebugTraces;

	/** How long debug probe lines persist. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Procedural Path|Debug",
		meta = (ClampMin = "0.0", EditCondition = "bDrawDebugTraces", Units = "s"))
	float DebugDrawDuration;

	/** Thickness of debug probe lines. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Procedural Path|Debug",
		meta = (ClampMin = "0.0", EditCondition = "bDrawDebugTraces"))
	float DebugDrawThickness;

private:
	/** Bridges a flat surface or gap, spanning from Start to the far edge found by FindAbyssEnd(). */
	void HandleAbyss(const FVector& Start);

	/** Climbs a wall face, using the surface normal to derive the axis the zigzag alternates along. */
	void HandleWall(const FVector& WallPoint, const FVector& WallNormal);

	/** Steps up a slope along the owner's facing direction. */
	void HandleSteepSlope(const FVector& SlopeStart);

	/**
	 * Walks forward from Start probing downward until ground is found, returning the first
	 * impact point. Falls back to the last probe origin if nothing is hit within the budget.
	 */
	FVector FindAbyssEnd(const FVector& Start) const;

	/** Builds the alternating climb points and forwards them to GenerateSpline(). */
	void GenerateZigzagSpline(const FVector& Start, const FVector& LateralAxis);

	/** Spawns SplineActorClass and populates its spline component with Points. */
	void GenerateSpline(const TArray<FVector>& Points);

	/** Issues a multi-trace on TraceChannel, ignoring the owner. Returns true on any hit. */
	bool PerformLineTrace(TArray<FHitResult>& OutHits, const FVector& Start, const FVector& End) const;

	/**
	 * Recomputes the cached dot-product thresholds from the editable angles.
	 *
	 * The constructor seeds these, but a UPROPERTY can be overwritten afterwards by
	 * serialization or by the details panel, so the cache is refreshed from PostLoad() and
	 * PostEditChangeProperty() as well. Computing it in the constructor alone would leave
	 * every instance that overrides the angles comparing against stale defaults.
	 */
	void RefreshCachedAngleThresholds();

	/**
	 * cos(WallAngleThreshold), precomputed so surface classification is a dot-product
	 * comparison instead of an Acos plus a radians-to-degrees conversion per probe.
	 * Cosine decreases monotonically over [0, 180] degrees, so "angle above threshold"
	 * is equivalent to "dot below cached cosine".
	 */
	float CachedWallNormalDot;

	/** cos(MaxSlopeAngle). See CachedWallNormalDot. */
	float CachedSlopeNormalDot;
};
