// Read-only smoke test. Run in a local map after a coherent build/deployment.
local areas = {};
NavMesh.GetAllAreas(areas);
if (areas.len() != NavMesh.GetNavAreaCount()) throw "NavMesh area count mismatch";
foreach (key, area in areas) {
    if (typeof key != "string" || key.find("area") != 0) throw "Incorrect nav table key";
    if (!area || !area.IsValid()) throw "Invalid area handle";
    local byid = NavMesh.GetNavAreaByID(area.GetID());
    if (!byid || byid.GetID() != area.GetID()) throw "Nav ID mismatch";
}
local ladders = {};
NavMesh.GetAllLadders(ladders);
if (ladders.len() != NavMesh.GetLadderCount()) throw "NavMesh ladder count mismatch";
foreach (key, ladder in ladders) {
    if (typeof key != "string" || key.find("ladder") != 0) throw "Incorrect ladder table key";
    if (!ladder || !ladder.IsValid()) throw "Invalid ladder handle";
    local byid = NavMesh.GetLadderByID(ladder.GetID());
    if (!byid || byid.GetID() != ladder.GetID()) throw "Ladder ID mismatch";
}
local radius = {};
NavMesh.GetNavAreasInRadius(Vector(0,0,0), 0.0, radius);
if (radius.len() != areas.len()) throw "Zero-radius query mismatch";
printl("TLS_NAV_SMOKE_PASS areas="+areas.len()+" ladders="+ladders.len());
