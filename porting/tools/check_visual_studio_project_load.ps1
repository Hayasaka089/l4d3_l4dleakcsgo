$ErrorActionPreference = 'Stop'
Add-Type -TypeDefinition @"
using System;
using System.Runtime.InteropServices;
[ComImport, Guid("00000016-0000-0000-C000-000000000046"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
public interface ITerrorOleMessageFilter {
 [PreserveSig] int HandleInComingCall(int type, IntPtr caller, int tick, IntPtr info);
 [PreserveSig] int RetryRejectedCall(IntPtr callee, int tick, int reject);
 [PreserveSig] int MessagePending(IntPtr callee, int tick, int pending);
}
public sealed class TerrorOleMessageFilter : ITerrorOleMessageFilter {
 [DllImport("ole32.dll")] private static extern int CoRegisterMessageFilter(ITerrorOleMessageFilter filter, out ITerrorOleMessageFilter previous);
 public static void Register() { ITerrorOleMessageFilter previous; CoRegisterMessageFilter(new TerrorOleMessageFilter(),out previous); }
 public static void Revoke() { ITerrorOleMessageFilter previous; CoRegisterMessageFilter(null,out previous); }
 public int HandleInComingCall(int type, IntPtr caller, int tick, IntPtr info) { return 0; }
 public int RetryRejectedCall(IntPtr callee, int tick, int reject) { return reject==2 && tick<120000 ? 250 : -1; }
 public int MessagePending(IntPtr callee, int tick, int pending) { return 2; }
}
"@
[TerrorOleMessageFilter]::Register()
$root = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '../..'))
$expectedProjects = ((Get-Content -Raw -LiteralPath (Join-Path $root 'porting/everything_terror_projects.json') | ConvertFrom-Json).projects).Count
$rows = [System.Collections.Generic.List[object]]::new()
$folders = [System.Collections.Generic.List[object]]::new()
function Inspect-TerrorProject($project) {
 $kind = $project.Kind
 if ($kind -in @('{2150E333-8FDC-42A3-9474-1A3956D46DE8}','{66A26720-8FB5-11D2-AA7E-00C04F688DDE}')) {
  $folders.Add([ordered]@{name=$project.Name;kind=$kind})
  foreach ($item in $project.ProjectItems) {
   if ($null -ne $item.SubProject) { Inspect-TerrorProject $item.SubProject }
  }
 } else {
  $configs = @()
  foreach ($configuration in $project.Object.Configurations) { $configs += $configuration.Name }
  $rows.Add([ordered]@{name=$project.Name;kind=$kind;path=$project.FullName;configurations=$configs})
  Write-Output ($project.Name + ': ' + ($configs -join ', '))
 }
}
$vs=$null
$result=1
try {
 $vs=New-Object -ComObject VisualStudio.DTE.17.0
 $vs.SuppressUI=$true
 $vs.UserControl=$false
 $vs.MainWindow.Visible=$false
 $vs.Solution.Open((Join-Path $root 'everything-terror.sln'))
 foreach ($project in $vs.Solution.Projects) { Inspect-TerrorProject $project }
 $failed=@($rows | Where-Object { $_.configurations.Count -ne 4 -or $_.kind -notin @('{BC8A1FFA-BEE3-4634-8014-F334798102B3}','{8BC9CEB8-8B4A-11D0-8D11-00A0C91BC942}') })
 $report=[ordered]@{visual_studio=$vs.Version;folders=$folders;projects=$rows;project_count=$rows.Count;failed=$failed.Count}
 $report | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath (Join-Path $root 'porting/logs/check_visual_studio_project_load.json') -Encoding UTF8
 if ($rows.Count -ne $expectedProjects -or $folders.Count -ne 4 -or $failed.Count -ne 0) { throw 'Visual Studio no cargo los 38 proyectos y cuatro carpetas esperados.' }
 Write-Output ('PASS: Visual Studio cargo '+$rows.Count+' proyectos C++ y 4 carpetas; cuatro configuraciones por proyecto.')
 $result=0
} catch {
 Write-Output ('FAILED: ' + $_.Exception.ToString())
} finally {
 if ($null -ne $vs) { try { $vs.Solution.Close($false); $vs.Quit() } catch { Write-Output $_.Exception.Message } }
 [TerrorOleMessageFilter]::Revoke()
}
exit $result
