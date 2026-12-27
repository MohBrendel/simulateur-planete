using UnrealBuildTool;

public class NuagesVisite : ModuleRules      // a part de Nuages, qui demarre avant que ProceduralMeshComponent soit charge
{
	public NuagesVisite(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "Nuages", "ProceduralMeshComponent" });
		PrivateDependencyModuleNames.AddRange(new string[] { "InputCore" });
		PrivateIncludePaths.Add(System.IO.Path.Combine(ModuleDirectory, "../Nuages"));      // Sol.h
	}
}
