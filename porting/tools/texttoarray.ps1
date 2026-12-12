[CmdletBinding()]
param
(
	[Parameter(Mandatory = $true, Position = 0)]
	[string]$InputPath,

	[Parameter(Mandatory = $true, Position = 1)]
	[string]$SymbolName,

	[Parameter(Mandatory = $true, Position = 2)]
	[string]$OutputPath
)

$ErrorActionPreference = 'Stop'

try
{
	if ($SymbolName -notmatch '^[A-Za-z_][A-Za-z0-9_]*$')
	{
		throw "Invalid C++ symbol name: $SymbolName"
	}

	$resolvedInput = (Resolve-Path -LiteralPath $InputPath).Path
	$bytes = [System.IO.File]::ReadAllBytes($resolvedInput)
	$builder = New-Object System.Text.StringBuilder

	[void]$builder.Append("static unsigned char $SymbolName[] = {`n    ")

	for ($i = 0; $i -lt $bytes.Length; ++$i)
	{
		[void]$builder.AppendFormat([Globalization.CultureInfo]::InvariantCulture, '0x{0:x2},', [int]$bytes[$i])

		if (($i % 20) -eq 19)
		{
			[void]$builder.Append("`n    ")
		}
	}

	# Keep the trailing NUL used by the original texttoarray.pl generator.
	[void]$builder.Append("0x00`n};`n")

	$resolvedOutput = [System.IO.Path]::GetFullPath($OutputPath)
	$outputDirectory = [System.IO.Path]::GetDirectoryName($resolvedOutput)
	if ($outputDirectory -and -not [System.IO.Directory]::Exists($outputDirectory))
	{
		[void][System.IO.Directory]::CreateDirectory($outputDirectory)
	}

	# The generated C header is ASCII and must not contain a UTF-8 BOM.
	[System.IO.File]::WriteAllText($resolvedOutput, $builder.ToString(), [System.Text.Encoding]::ASCII)
	exit 0
}
catch
{
	[Console]::Error.WriteLine("texttoarray.ps1: {0}", $_.Exception.Message)
	exit 1
}
