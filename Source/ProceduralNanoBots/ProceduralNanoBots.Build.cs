// Copyright (c) Victor Rivas Perez. All Rights Reserved.

using UnrealBuildTool;

public class ProceduralNanoBots : ModuleRules
{
	public ProceduralNanoBots(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		// Kept to what the module actually compiles against. "PCG" used to be listed here for
		// three includes in CreateComponent.h that no symbol referenced; the dependency pulled
		// the whole PCG module into every build of this target for nothing. The PCG plugin
		// itself stays enabled in the .uproject - it is used from Blueprint, not from C++.
		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
		});
	}
}
