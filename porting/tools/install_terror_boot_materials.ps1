[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$L4D2Root,
    [Parameter(Mandatory)][string[]]$ModRoots,
    [Parameter(Mandatory)][string]$ManifestPath
)
$ErrorActionPreference = 'Stop'

function Test-BootMaterial([string]$Path) {
    if (!(Test-Path -LiteralPath $Path -PathType Leaf)) { return $false }
    $stream = [IO.File]::OpenRead($Path)
    try {
        if ([IO.Path]::GetExtension($Path) -ne '.vtf') { return $stream.Length -gt 0 }
        $reader = [IO.BinaryReader]::new($stream)
        return $stream.Length -ge 16 -and $reader.ReadUInt32() -eq 0x00465456
    } finally {
        $stream.Dispose()
    }
}

$assets = Get-Content -Raw -LiteralPath $ManifestPath | ConvertFrom-Json
$pending = @(
    foreach ($asset in $assets) {
        $entry = if ($asset.vpk_entry) { $asset.vpk_entry } else { $asset.source_entry }
        foreach ($root in $ModRoots) {
            $path = Join-Path $root $asset.path
            if (!(Test-BootMaterial $path)) { @{ Source = $entry; Destination = $path } }
        }
    }
)
if (!$pending.Count) { return }

if (!('TerrorBootVpk' -as [type])) {
    Add-Type -TypeDefinition @"
using System;
using System.Collections.Generic;
using System.IO;
using System.Text;

public static class TerrorBootVpk
{
    private static string ReadString(BinaryReader reader)
    {
        var bytes = new List<byte>();
        byte value;
        while ((value = reader.ReadByte()) != 0)
            bytes.Add(value);
        return Encoding.UTF8.GetString(bytes.ToArray());
    }

    private static uint Crc32(byte[] data)
    {
        uint crc = 0xffffffff;
        foreach (byte value in data)
        {
            crc ^= value;
            for (int bit = 0; bit < 8; ++bit)
                crc = (crc >> 1) ^ ((crc & 1) != 0 ? 0xedb88320u : 0u);
        }
        return ~crc;
    }

    public static Dictionary<string, byte[]> Read(string directory, string[] names)
    {
        var assets = new Dictionary<string, byte[]>(StringComparer.OrdinalIgnoreCase);
        var wanted = new HashSet<string>(names, StringComparer.OrdinalIgnoreCase);
        using (var file = File.OpenRead(directory))
        using (var reader = new BinaryReader(file))
        {
            if (reader.ReadUInt32() != 0x55aa1234)
                throw new InvalidDataException("Invalid VPK signature: " + directory);
            uint version = reader.ReadUInt32();
            uint treeLength = reader.ReadUInt32();
            int headerLength = version == 1 ? 12 : version == 2 ? 28 : 0;
            if (headerLength == 0 || headerLength + (long)treeLength > file.Length)
                throw new InvalidDataException("Invalid VPK header: " + directory);
            long dataStart = headerLength + (long)treeLength;
            file.Position = headerLength;
            using (var tree = new BinaryReader(new MemoryStream(reader.ReadBytes(checked((int)treeLength)))))
            {
                string extension, folder, name;
                while ((extension = ReadString(tree)) != "")
                while ((folder = ReadString(tree)) != "")
                while ((name = ReadString(tree)) != "")
                {
                    uint crc = tree.ReadUInt32();
                    ushort preloadLength = tree.ReadUInt16();
                    ushort archive = tree.ReadUInt16();
                    uint offset = tree.ReadUInt32();
                    uint length = tree.ReadUInt32();
                    if (tree.ReadUInt16() != 0xffff)
                        throw new InvalidDataException("Invalid VPK entry: " + name);
                    string key = (folder == " " ? "" : folder + "/") + name + "." + extension;
                    if (!wanted.Contains(key))
                    {
                        tree.BaseStream.Seek(preloadLength, SeekOrigin.Current);
                        continue;
                    }

                    var data = new byte[checked((int)(preloadLength + length))];
                    if (tree.Read(data, 0, preloadLength) != preloadLength)
                        throw new EndOfStreamException(key);
                    if (length > 0)
                    {
                        string archivePath = directory.Substring(0, directory.Length - "_dir.vpk".Length)
                            + "_" + archive.ToString("000") + ".vpk";
                        using (var chunk = File.OpenRead(archive == 0x7fff ? directory : archivePath))
                        {
                            chunk.Position = offset + (archive == 0x7fff ? dataStart : 0);
                            int position = preloadLength;
                            while (position < data.Length)
                            {
                                int read = chunk.Read(data, position, data.Length - position);
                                if (read == 0) throw new EndOfStreamException(key);
                                position += read;
                            }
                        }
                    }
                    if (Crc32(data) != crc)
                        throw new InvalidDataException("Invalid VPK checksum: " + key);
                    assets.Add(key, data);
                    if (assets.Count == wanted.Count) return assets;
                }
            }
        }
        return assets;
    }
}
"@
}

$entries = [string[]]@($pending | ForEach-Object { $_.Source } | Sort-Object -Unique)
$package = Join-Path $L4D2Root 'left4dead2/pak01_dir.vpk'
$originals = [TerrorBootVpk]::Read($package, $entries)
foreach ($entry in $entries) {
    if (!$originals.ContainsKey($entry)) { throw "Falta el material $entry en $package" }
    $bytes = $originals[$entry]
    if ([IO.Path]::GetExtension($entry) -eq '.vtf' -and
        ($bytes.Length -lt 16 -or [BitConverter]::ToUInt32($bytes, 0) -ne 0x00465456)) {
        throw "La textura $entry no tiene una cabecera VTF valida."
    }
}
foreach ($asset in $pending) {
    $target = $asset.Destination
    [void][IO.Directory]::CreateDirectory((Split-Path -Parent $target))
    $temporary = "$target.$([guid]::NewGuid().ToString('N')).tmp"
    try {
        [IO.File]::WriteAllBytes($temporary, $originals[$asset.Source])
        if (Test-Path -LiteralPath $target -PathType Leaf) {
            if (!(Test-BootMaterial $target)) { [IO.File]::Replace($temporary, $target, [NullString]::Value) }
        } else {
            [IO.File]::Move($temporary, $target)
        }
    } finally {
        if (Test-Path -LiteralPath $temporary -PathType Leaf) { Remove-Item -LiteralPath $temporary }
    }
}
Write-Host "$($pending.Count) materiales de arranque verificados y preparados."
