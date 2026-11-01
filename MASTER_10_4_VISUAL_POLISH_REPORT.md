# MASTER 10.4 — Visual Polish və Mobile Input Hesabatı

Tarix: 2026-10-22  
Əhatə: Unreal Engine layihəsi, Win64 Development/Automation  
Təhlükəsizlik: yalnız lokal Unreal source/config və lokal test xəritəsi dəyişdirilib; production/pilot Worker, billing və real XP/Coin balanslarına toxunulmayıb.

## Nəticə

| Tapşırıq | Status | Sübut və nəticə |
|---|---|---|
| Default virtual joystick-lərin tam söndürülməsi | **KEÇİB (PASS)** | `Config/DefaultInput.ini` və `Config/DefaultEngine.ini` daxilində `bShowVirtualJoystick=False`, `DefaultTouchInterface=None`; iki virtual joystick asset-i artıq seçilmir. |
| Player Controller touch siyasəti | **KEÇİB (PASS)** | `ADominoPlayerController::BeginPlay()` `bShowMouseCursor=true`, `bEnableTouchEvents=true` və `ActivateTouchInterface(nullptr)` tətbiq edir. |
| Touch placement-in qorunması | **KEÇİB (PASS)** | `Dominonline.Master10_4.Input.VirtualJoystickAndTouchPlacement`: joystick config, touch target həlli və legal placement destination yoxlamaları keçdi. |
| Cafe exposure və kamera keçidlərində sabit parlaqlıq | **KEÇİB (PASS)** | `CafeExposure` `AutoExposureMethod=AEM_Manual` ilə kilidlənib; UE 5.8-də MinEV100/MaxEV100 qarşılığı olan `AutoExposureMinBrightness=1.0` və `AutoExposureMaxBrightness=1.0` bərabər saxlanılır, bias 1.35-ə qaldırılıb. |
| Taxta masa, domino və şəkər qabı material/kontrast regressiyası | **KEÇİB (PASS)** | MASTER 10.2 cafe/UI regression suite-i 39/39 PASS; premium furniture, placement alignment və lighting scalability testləri keçdi. |
| Win64 build və MASTER 10.4 Automation | **KEÇİB (PASS)** | UnrealEditor Win64 Development build uğurlu; yeni suite 2/2 PASS, 0 failure. |
| Fiziki Android cihazında touch/joystick yoxlaması | **HƏLƏ YOXLANMAYIB (UNTESTED)** | Bu icrada Android cihazı qoşulmayıb; Win64 NullRHI və mənbə/config yoxlamaları tamamlanıb. |

Heç bir iş **BLOKLANIB (BLOCKED)** vəziyyətində deyil.

## Tətbiq edilən dəyişikliklər

- `Config/DefaultInput.ini`: `bShowVirtualJoystick=False`, `DefaultTouchInterface=None`.
- `Config/DefaultEngine.ini`: eyni InputSettings override-ları paketlənmiş config üçün də sabitlənib.
- `Source/Dominonline/DominoPlayerController.cpp`: controller play-ə daxil olduqda touch interface null-a çəkilir və mouse/touch input açıq saxlanılır.
- `Source/Dominonline/DominoCafeEnvironmentV2.cpp`: mobile görünürlük üçün manual exposure, bərabər brightness limitləri və +1.35 EV ekvivalent bias tətbiq edilir. UE 5.8 public API-si `MinEV100/MaxEV100` adlarını deyil, `AutoExposureMinBrightness/MaxBrightness` adlarını təqdim edir.
- `Source/Dominonline/DominoMaster104Test.cpp`: joystick siyasəti, touch placement yolu və runtime exposure lock üçün iki automation test.
- `tools/validate_master104_input.ps1`: static policy yoxlaması və Win64 UnrealEditor automation runner.

## Test və build əmrləri

```powershell
& 'C:\Program Files\Epic Games\UE_5.8\Engine\Build\BatchFiles\Build.bat' `
  DominonlineEditor Win64 Development `
  '-Project=C:\Users\Senan Ehmedov\Documents\Unreal Projects\Dominonline\Dominonline.uproject' `
  -WaitMutex -NoXGE -MaxParallelActions=1

& '.\tools\validate_master104_input.ps1'
& '.\tools\validate_master102_ux.ps1'
```

## Evidence

- [Win64 MASTER 10.4 automation summary](Saved/Master10_4/Win64-Automation-20261022T195656Z-2418cfd1fe7c4cf4b4051c321eb999fd/summary.json)
- [Win64 automation JSON report](Saved/Master10_4/Win64-Automation-20261022T195656Z-2418cfd1fe7c4cf4b4051c321eb999fd/Automation/index.json)
- [Win64 Unreal log](Saved/Master10_4/Win64-Automation-20261022T195656Z-2418cfd1fe7c4cf4b4051c321eb999fd/unreal.log)
- [MASTER 10.2 regression summary](Saved/Master10_2/Regression-20261022T195747Z-f677626361e04e02bd523c53d3961a3d/summary.json)
- [Editor build log](Saved/Master10_4/build-editor.log)
