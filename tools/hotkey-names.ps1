<#
Writes mods\the-one-patch\src\hotkey_names.h from mods\the-one-patch\hotkeys.json: the slot id and
name of every key players can change, in the file's order. Run it after changing which keys
hotkeys.json lists or their order; names, groups and defaults need no rebuild of the table.

    ./tools/hotkey-names.ps1
#>
$ErrorActionPreference = 'Stop'
$mod = Join-Path $PSScriptRoot '..\mods\the-one-patch'
$keys = (Get-Content (Join-Path $mod 'hotkeys.json') -Raw -Encoding UTF8 | ConvertFrom-Json).keys

$lines = @(
    '/* The hotkeys players can change, in the order of hotkeys.json (which Hotkeys.ini follows),',
    ' * with their slot ids. Generated from hotkeys.json by tools/hotkey-names.ps1; do not edit. */',
    '#pragma once', '', 'static const struct {', '    unsigned short id;', '    const char *name;',
    '} hotkey_names[] = {')
$row = '   '
foreach ($k in $keys) {
    $item = ' {{{0}, "{1}"}},' -f $k.id, $k.name
    if ($row.Length + $item.Length -gt 104) {
        $lines += $row
        $row = '   '
    }
    $row += $item
}
$lines += $row
$lines += '};', '#define HOTKEY_NAME_COUNT ((int)(sizeof hotkey_names / sizeof hotkey_names[0]))', ''
$out = Join-Path $mod 'src\hotkey_names.h'
[IO.File]::WriteAllText($out, ($lines -join "`n"))
"wrote $out ($($keys.Count) keys)"
