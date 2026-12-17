$axf = Get-ChildItem gcc\*.axf | Select-Object -First 1
if (-not $axf) { Write-Host "ERRO: nenhum .axf em gcc\ - o build falhou, nada foi gravado"; exit 1 }
Write-Host "Gravando $($axf.Name)"
@("r","h","loadfile gcc\$($axf.Name)","r","g","exit") | Set-Content -Encoding ascii Flash.jlink
& "C:\Program Files\SEGGER\JLink_V984\JLink.exe" -Device EFM32GG990F1024 -If SWD -Speed 4000 -AutoConnect 1 -CommanderScript Flash.jlink
