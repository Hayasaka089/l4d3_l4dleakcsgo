"""Check that Terror's deployment targets do not copy removed or missing resources.

This inspects the actual MSBuild target items without deploying into the game.
"""

from pathlib import Path
import glob
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parents[2]
targets_file = ROOT / "Directory.Build.targets"
targets = ET.parse(targets_file).getroot()

obsolete = ("portal_taunt_events.res", "terror_survival_events.res",
            "TerrorAbilityStatus.res", "TerrorSpawnStatus.res")
source = targets_file.read_text(encoding="utf-8-sig")
for name in obsolete:
    assert name not in source, f"Obsolete deployment resource: {name}"

for obsolete_source in (
    "game/server/terror/portal_taunt_events.res",
    "game/client/terror/resource/terror_survival_events.res",
    "game/client/terror/resource/UI/HUD/TerrorAbilityStatus.res",
    "game/client/terror/resource/UI/HUD/TerrorSpawnStatus.res",
):
    assert not (ROOT / obsolete_source).exists(), obsolete_source

deploy_targets = (
    "DeployTerrorEscapeResources",
    "DeployTerrorStartupMovies",
)

for name in deploy_targets:
    target = next((item for item in targets.findall("Target")
                   if item.get("Name") == name), None)
    assert target is not None, f"Required deployment target is missing: {name}"

    for element in target.iter():
        items = []
        if element.get("Include"):
            items.extend(element.get("Include").split(";"))
        # Copy SourceFiles may be an item list or a direct path.
        if element.tag == "Copy" and element.get("SourceFiles"):
            items.extend(element.get("SourceFiles").split(";"))

        for item in items:
            prefix = "$(TerrorSourceRoot)"
            if not item.startswith(prefix):
                continue
            relative = item[len(prefix):].replace("\\", "/")
            # Exclude expressions resolved by MSBuild at execution time.
            if "$(" in relative or "%(" in relative or "@(" in relative:
                continue
            matches = glob.glob(str(ROOT / relative))
            assert matches, f"{name}: no source for {relative}"
            assert all(Path(path).is_file() for path in matches), (name, item)

print("PASS: no removed .res copies; all remaining Escape/startup deployment sources exist")
