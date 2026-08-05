// Copyright (c) Victor Rivas Perez. All Rights Reserved.

#include "CreateComponent.h"

#include "Components/SplineComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "ProceduralNanoBots.h"
#include "SceneTypes.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	/**
	 * Class defaults. Kept next to the constructor rather than as in-class initialisers so the
	 * whole tuning surface of the component can be read in one place, and so the derived
	 * thresholds below them can be seeded from the same values in the initialisation list.
	 */
	constexpr float DefaultDetectionRange = 1000.0f;
	constexpr float DefaultWallAngleThreshold = 80.0f;
	constexpr float DefaultMaxSlopeAngle = 45.0f;

	constexpr int32 DefaultBridgeSegmentCount = 5;

	constexpr int32 DefaultSlopeStepCount = 10;
	constexpr float DefaultSlopeStepHeight = 50.0f;
	constexpr float DefaultSlopeStepForwardDistance = 100.0f;

	constexpr int32 DefaultZigzagStepCount = 10;
	constexpr float DefaultZigzagWidth = 300.0f;
	constexpr float DefaultZigzagHeightStep = 150.0f;

	constexpr float DefaultAbyssProbeStepDistance = 100.0f;
	constexpr float DefaultAbyssProbeDepth = 500.0f;
	constexpr int32 DefaultMaxAbyssProbeSteps = 20;

	constexpr float DefaultDebugDrawDuration = 5.0f;
	constexpr float DefaultDebugDrawThickness = 1.0f;

	/** A spline needs a start and an end; anything shorter cannot describe a path. */
	constexpr int32 MinPointsForSpline = 2;

	/**
	 * Optional convenience default for SplineActorClass, resolved once when the CDO is built.
	 * Absent in projects that do not ship this asset, which is why the result is checked and
	 * the property is left null rather than assumed valid.
	 */
	const TCHAR* const DefaultSplineActorPath = TEXT("/Game/BPs/PCG_SplineActor.PCG_SplineActor");

	/** Tag applied to every probe so these queries can be isolated in the collision analyzer. */
	const FName SurfaceProbeTraceTag(TEXT("ProceduralNanoBots_SurfaceProbe"));

	const FColor DebugProbeHitColor = FColor::Green;
	const FColor DebugProbeMissColor = FColor::Red;
}

UCreateComponent::UCreateComponent()
	: DetectionRange(DefaultDetectionRange)
	, TraceChannel(ECC_Visibility)
	, WallAngleThreshold(DefaultWallAngleThreshold)
	, MaxSlopeAngle(DefaultMaxSlopeAngle)
	, SplineActorClass(nullptr)
	, BridgeSegmentCount(DefaultBridgeSegmentCount)
	, SlopeStepCount(DefaultSlopeStepCount)
	, SlopeStepHeight(DefaultSlopeStepHeight)
	, SlopeStepForwardDistance(DefaultSlopeStepForwardDistance)
	, ZigzagStepCount(DefaultZigzagStepCount)
	, ZigzagWidth(DefaultZigzagWidth)
	, ZigzagHeightStep(DefaultZigzagHeightStep)
	, AbyssProbeStepDistance(DefaultAbyssProbeStepDistance)
	, AbyssProbeDepth(DefaultAbyssProbeDepth)
	, MaxAbyssProbeSteps(DefaultMaxAbyssProbeSteps)
	, bDrawDebugTraces(true)
	, DebugDrawDuration(DefaultDebugDrawDuration)
	, DebugDrawThickness(DefaultDebugDrawThickness)
	, CachedWallNormalDot(FMath::Cos(FMath::DegreesToRadians(DefaultWallAngleThreshold)))
	, CachedSlopeNormalDot(FMath::Cos(FMath::DegreesToRadians(DefaultMaxSlopeAngle)))
{
	// Path generation is driven explicitly through DetectEnvironment(). Leaving ticking on
	// would cost a component tick registration and a per-frame dispatch for an empty body.
	PrimaryComponentTick.bCanEverTick = false;

	// FClassFinder is only valid while the CDO is being constructed, which is why this cannot
	// move out of the constructor into RefreshCachedAngleThresholds() or PostLoad().
	static ConstructorHelpers::FClassFinder<AActor> SplineActorFinder(DefaultSplineActorPath);
	if (SplineActorFinder.Succeeded())
	{
		SplineActorClass = SplineActorFinder.Class;
	}
}

void UCreateComponent::PostLoad()
{
	Super::PostLoad();

	// Serialised property values have just replaced the constructor defaults.
	RefreshCachedAngleThresholds();
}

#if WITH_EDITOR
void UCreateComponent::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);

	RefreshCachedAngleThresholds();
}
#endif

void UCreateComponent::RefreshCachedAngleThresholds()
{
	CachedWallNormalDot = FMath::Cos(FMath::DegreesToRadians(WallAngleThreshold));
	CachedSlopeNormalDot = FMath::Cos(FMath::DegreesToRadians(MaxSlopeAngle));
}

void UCreateComponent::DetectEnvironment()
{
	const AActor* Owner = GetOwner();
	if (!Owner)
	{
		UE_LOG(LogProceduralNanoBots, Error, TEXT("DetectEnvironment called on a component with no owner."));
		return;
	}

	const FVector TraceStart = Owner->GetActorLocation();
	const FVector TraceEnd = TraceStart - FVector::UpVector * DetectionRange;

	TArray<FHitResult> HitResults;
	if (!PerformLineTrace(HitResults, TraceStart, TraceEnd) || HitResults.Num() == 0)
	{
		UE_LOG(LogProceduralNanoBots, Verbose,
			TEXT("No surface found within %.0f uu below %s."), DetectionRange, *Owner->GetName());
		return;
	}

	const FHitResult& Hit = HitResults[0];

	// How far the surface is tilted from horizontal, expressed as the cosine of that angle:
	// 1 is flat ground, 0 is a vertical face. Compared against the cached cosines rather than
	// converted back to degrees, which keeps an Acos out of the per-probe path and sidesteps
	// the domain clamping an Acos on a floating-point dot product would need.
	const float SurfaceNormalDot = FVector::DotProduct(Hit.ImpactNormal, FVector::UpVector);

	if (SurfaceNormalDot < CachedWallNormalDot)
	{
		HandleWall(Hit.ImpactPoint, Hit.ImpactNormal);
	}
	else if (SurfaceNormalDot < CachedSlopeNormalDot)
	{
		HandleSteepSlope(Hit.ImpactPoint);
	}
	else
	{
		HandleAbyss(Hit.ImpactPoint);
	}
}

void UCreateComponent::HandleAbyss(const FVector& Start)
{
	const FVector EndPoint = FindAbyssEnd(Start);

	TArray<FVector> SplinePoints;
	SplinePoints.Reserve(BridgeSegmentCount + 1);

	for (int32 SegmentIndex = 0; SegmentIndex <= BridgeSegmentCount; ++SegmentIndex)
	{
		const float Alpha = static_cast<float>(SegmentIndex) / static_cast<float>(BridgeSegmentCount);
		SplinePoints.Add(FMath::Lerp(Start, EndPoint, Alpha));
	}

	GenerateSpline(SplinePoints);
}

void UCreateComponent::HandleWall(const FVector& WallPoint, const FVector& WallNormal)
{
	// The climb runs straight up, so the axis the zigzag alternates along has to come from the
	// wall normal. Deriving it from the climb direction instead yields CrossProduct(Up, Up),
	// the zero vector - which collapses the zigzag into a straight vertical line.
	FVector LateralAxis = FVector::CrossProduct(FVector::UpVector, WallNormal).GetSafeNormal();

	if (LateralAxis.IsNearlyZero())
	{
		// Normal is (near) vertical, so it defines no wall face to alternate across. Fall back
		// to the owner's right so the climb still spreads instead of degenerating to a line.
		const AActor* Owner = GetOwner();
		LateralAxis = Owner ? Owner->GetActorRightVector() : FVector::RightVector;
	}

	GenerateZigzagSpline(WallPoint, LateralAxis);
}

void UCreateComponent::HandleSteepSlope(const FVector& SlopeStart)
{
	const AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	const FVector ForwardStep = Owner->GetActorForwardVector() * SlopeStepForwardDistance;
	const FVector RiseStep = FVector::UpVector * SlopeStepHeight;

	TArray<FVector> SplinePoints;
	SplinePoints.Reserve(SlopeStepCount);

	FVector CurrentPoint = SlopeStart;
	for (int32 StepIndex = 0; StepIndex < SlopeStepCount; ++StepIndex)
	{
		CurrentPoint += RiseStep + ForwardStep;
		SplinePoints.Add(CurrentPoint);
	}

	GenerateSpline(SplinePoints);
}

FVector UCreateComponent::FindAbyssEnd(const FVector& Start) const
{
	const AActor* Owner = GetOwner();
	if (!Owner)
	{
		return Start;
	}

	const FVector ProbeStep = Owner->GetActorForwardVector() * AbyssProbeStepDistance;
	const FVector ProbeDrop = -FVector::UpVector * AbyssProbeDepth;

	// Declared outside the loop so the array's allocation is reused across probes instead of
	// being reallocated on every iteration.
	TArray<FHitResult> HitResults;
	FVector ProbeOrigin = Start;

	for (int32 StepIndex = 0; StepIndex < MaxAbyssProbeSteps; ++StepIndex)
	{
		ProbeOrigin += ProbeStep;

		HitResults.Reset();
		if (PerformLineTrace(HitResults, ProbeOrigin, ProbeOrigin + ProbeDrop) && HitResults.Num() > 0)
		{
			return HitResults[0].ImpactPoint;
		}
	}

	UE_LOG(LogProceduralNanoBots, Warning,
		TEXT("No far edge found within %d probes (%.0f uu ahead); bridging to the probe limit instead."),
		MaxAbyssProbeSteps, MaxAbyssProbeSteps * AbyssProbeStepDistance);

	return ProbeOrigin;
}

void UCreateComponent::GenerateZigzagSpline(const FVector& Start, const FVector& LateralAxis)
{
	const FVector RiseStep = FVector::UpVector * ZigzagHeightStep;
	const FVector LateralOffset = LateralAxis * ZigzagWidth;

	TArray<FVector> Points;
	Points.Reserve(ZigzagStepCount);

	FVector ClimbPoint = Start;
	for (int32 StepIndex = 0; StepIndex < ZigzagStepCount; ++StepIndex)
	{
		ClimbPoint += RiseStep;

		// The offset is applied to the climb axis rather than accumulated into it, so the path
		// alternates evenly either side of the wall instead of drifting away from it.
		const float LateralSign = (StepIndex % 2 == 0) ? 1.0f : -1.0f;
		Points.Add(ClimbPoint + LateralOffset * LateralSign);
	}

	GenerateSpline(Points);
}

void UCreateComponent::GenerateSpline(const TArray<FVector>& Points)
{
	if (Points.Num() < MinPointsForSpline)
	{
		UE_LOG(LogProceduralNanoBots, Warning,
			TEXT("Spline generation skipped: %d point(s) supplied, %d required."),
			Points.Num(), MinPointsForSpline);
		return;
	}

	if (!SplineActorClass)
	{
		UE_LOG(LogProceduralNanoBots, Warning,
			TEXT("Spline generation skipped: SplineActorClass is unset on %s."), *GetName());
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	AActor* SplineActor = World->SpawnActor<AActor>(SplineActorClass, Points[0], FRotator::ZeroRotator);
	if (!SplineActor)
	{
		UE_LOG(LogProceduralNanoBots, Warning,
			TEXT("Failed to spawn spline actor of class %s."), *SplineActorClass->GetName());
		return;
	}

	USplineComponent* Spline = SplineActor->FindComponentByClass<USplineComponent>();
	if (!Spline)
	{
		UE_LOG(LogProceduralNanoBots, Warning,
			TEXT("Spawned actor %s has no USplineComponent; it cannot carry a generated path."),
			*SplineActor->GetName());
		return;
	}

	Spline->ClearSplinePoints(/*bUpdateSpline=*/false);
	for (const FVector& Point : Points)
	{
		Spline->AddSplinePoint(Point, ESplineCoordinateSpace::World, /*bUpdateSpline=*/false);
	}

	// Deferred to a single rebuild: updating per point re-evaluates the whole curve each time.
	Spline->UpdateSpline();
}

bool UCreateComponent::PerformLineTrace(TArray<FHitResult>& OutHits, const FVector& Start, const FVector& End) const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	const FCollisionQueryParams Params(SurfaceProbeTraceTag, /*bTraceComplex=*/false, GetOwner());
	const bool bHit = World->LineTraceMultiByChannel(OutHits, Start, End, TraceChannel, Params);

#if ENABLE_DRAW_DEBUG
	if (bDrawDebugTraces)
	{
		DrawDebugLine(World, Start, End, bHit ? DebugProbeHitColor : DebugProbeMissColor,
			/*bPersistentLines=*/false, DebugDrawDuration, SDPG_World, DebugDrawThickness);
	}
#endif

	return bHit;
}
