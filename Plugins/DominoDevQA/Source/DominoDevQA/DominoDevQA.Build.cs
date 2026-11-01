using UnrealBuildTool;
public class DominoDevQA : ModuleRules
{
    public DominoDevQA(ReadOnlyTargetRules Target) : base(Target)
    {
        if (Target.Configuration != UnrealTargetConfiguration.Development)
            throw new BuildException("DominoDevQA is temporary and must never be compiled outside Development.");
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        // This project's native game headers live at the module root.
        PrivateIncludePaths.Add(System.IO.Path.Combine(Target.ProjectFile.Directory.FullName,"Source","Dominonline"));
        PrivateDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "UMG", "Slate", "SlateCore", "HTTP", "Json", "Dominonline" });
    }
}
