using UnrealBuildTool;

public class DominonlineServerTarget : TargetRules
{
    public DominonlineServerTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Server;
        DefaultBuildSettings = BuildSettingsVersion.V7;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_8;
        ExtraModuleNames.Add("Dominonline");
    }
}
