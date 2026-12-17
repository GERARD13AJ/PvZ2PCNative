$d = Get-PSDrive C
"Free bytes: $($d.Free)"
"Free GiB: $([math]::Round($d.Free/1GB,3))"
foreach ($p in 'build-win64\pvz2native\Release\pvz2native.exe','build-win64\pvz2native\Release\z.dll') {
  if (Test-Path $p) { "{0} = {1}" -f (Resolve-Path $p), (Get-Item $p).Length }
  else { "MISSING: $p" }
}
