using UnrealBuildTool;

/// <summary>
/// rcheevos, RetroAchievements' own library, as its release gives it: the parts a client of achievements needs, in C.
/// </summary>
public class Rcheevos : ModuleRules
{
	public Rcheevos(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.NoPCHs;
		bUseUnity = false;
		CppCompileWarningSettings.UndefinedIdentifierWarningLevel = WarningLevel.Off;
		CppCompileWarningSettings.ShadowVariableWarningLevel = WarningLevel.Off;
		CppCompileWarningSettings.UnsafeTypeCastWarningLevel = WarningLevel.Off;
		PrivateDependencyModuleNames.Add("Core");
		PublicSystemIncludePaths.Add(System.IO.Path.Combine(ModuleDirectory, "include"));
		PrivateIncludePaths.Add(System.IO.Path.Combine(ModuleDirectory, "src"));
		// The library's own words for how it is linked; who uses it says RC_IMPORT where this says RC_SHARED.
		PrivateDefinitions.Add(Target.LinkType == TargetLinkType.Modular ? "RC_SHARED=1" : "RC_STATIC=1");
		// Its license goes with every copy of the game.
		RuntimeDependencies.Add(System.IO.Path.Combine(ModuleDirectory, "LICENSE"), StagedFileType.NonUFS);
		// The game calls it from one thread alone.
		PrivateDefinitions.Add("RC_NO_THREADS=1");
	}
}
