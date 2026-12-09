param(
    [Parameter(Mandatory)][string]$Source,
    [Parameter(Mandatory)][ValidatePattern('^[A-Za-z_][A-Za-z0-9_]*$')][string]$Symbol,
    [Parameter(Mandatory)][string]$Output
)

$ErrorActionPreference = 'Stop'
$bytes = [IO.File]::ReadAllBytes($Source)
$header = [Text.StringBuilder]::new()
[void]$header.AppendLine("static unsigned char $Symbol[] = {")
for ($offset = 0; $offset -lt $bytes.Length; $offset += 20) {
    $length = [Math]::Min(20, $bytes.Length - $offset)
    $line = [BitConverter]::ToString($bytes, $offset, $length).ToLowerInvariant().Replace('-', ',0x')
    [void]$header.AppendLine("    0x$line,")
}
[void]$header.AppendLine('    0x00')
[void]$header.AppendLine('};')
[IO.File]::WriteAllText($Output, $header.ToString(), [Text.Encoding]::ASCII)
