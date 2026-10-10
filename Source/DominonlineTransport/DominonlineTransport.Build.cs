using UnrealBuildTool;

public class DominonlineTransport : ModuleRules
{
    public DominonlineTransport(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PrivateDependencyModuleNames.AddRange(new[] { "Core", "PacketHandler", "AESGCMHandlerComponent", "PlatformCrypto" });
    }
}
