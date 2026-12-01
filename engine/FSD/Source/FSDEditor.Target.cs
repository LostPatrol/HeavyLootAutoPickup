// Build the editor used to cook the Blueprint-only Pak.
using UnrealBuildTool;

public class FSDEditorTarget : TargetRules
{
    // Register the authoring module with the UE 4.27 editor.
    public FSDEditorTarget(TargetInfo target) : base(target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.V2;
        ExtraModuleNames.Add("FSD");
    }
}
