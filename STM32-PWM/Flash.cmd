@echo off
cd /d "%~dp0"
echo NUCLEO-F429ZI ONLY. This replaces the current firmware.
choice /C YN /M "Flash Variant 2 now"
if errorlevel 2 exit /b
if not errorlevel 1 exit /b
make
if errorlevel 1 goto fail
openocd -f interface/stlink.cfg -f target/stm32f4x.cfg -c "program build_F429ZI/STM32F429ZI.hex verify reset exit"
if errorlevel 1 goto fail
echo Verified. Board reset.
pause
exit /b 0
:fail
echo Build or flash failed. Check the ST-LINK cable and close other debug sessions.
pause
exit /b 1
