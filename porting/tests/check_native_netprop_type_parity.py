"""Native L4D2 NetProps.GetPropType return contract versus port source.

Static comparison of a real server.so decompile and the production implementation.
This is an API contract regression, NOT proof of client replication or gameplay.
"""
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
NATIVE = Path("C:/ReverseEngineering/L4D2/Server/Exports/server.so_ALL_decompiled.cpp")
SOURCE = ROOT / "game/server/vscript_server.cpp"

if not NATIVE.is_file():
    raise SystemExit(f"Original L4D2 decomp unavailable: {NATIVE}")

original = NATIVE.read_text(errors="replace")
assert "//===== FUN_0074abb0 @ 0074abb0 =====" in original
native_get_type = original.split("//===== FUN_0074abb0 @ 0074abb0 =====", 1)[1].split(
    "//===== FUN_", 1
)[0]
for expected in (
    '"integer"', '"float"', '"Vector"', '"VectorXY"', '"string"', '"array"', '"table"'
):
    assert expected in native_get_type, ("Missing original return contract", expected)

source = SOURCE.read_bytes().decode("latin-1")
result = source.split("struct TerrorNetProp", 1)[1].split("};", 1)[0]
resolver = source.split("TerrorNetProp DescribeTerrorSendProp(", 1)[1].split(
    "TerrorNetProp FindTerrorNetProp(", 1
)[0]
type_reader = source.split("const char *GetPropType( HSCRIPT entity", 1)[1].split(
    "bool GetPropInfo(", 1
)[0]
assert "TerrorNetPropType containerType = NETPROP_INVALID" in result
assert "prop->GetType() == DPT_Array" in resolver
assert "result.containerType = NETPROP_ARRAY" in resolver
assert "prop->GetType() == DPT_DataTable" in resolver
assert "result.containerType = NETPROP_TABLE" in resolver
assert "prop.containerType != NETPROP_INVALID ? prop.containerType : prop.type" in type_reader
for expected in (
    'case NETPROP_INT:', 'case NETPROP_BOOL:', 'case NETPROP_HANDLE: return "integer";',
    'case NETPROP_ARRAY: return "array";', 'case NETPROP_TABLE: return "table";'
):
    assert expected in type_reader, ("Missing native type parity", expected)

# Regression: native CNetPropManager reports handles as DPT_Int ("integer");
# no bool/instance strings are returned by its GetPropType implementation.
assert 'case NETPROP_BOOL: return "bool";' not in type_reader
assert 'case NETPROP_HANDLE:\n' not in type_reader
assert "case NETPROP_HANDLE: return \"integer\";" in type_reader
print("PASS: original L4D2 NetProps.GetPropType contracts mapped to port container and handle types")
