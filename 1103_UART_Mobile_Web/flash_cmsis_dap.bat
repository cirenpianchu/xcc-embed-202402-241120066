@echo off
chcp 65001 >nul
set "OCD=D:\STM32CubeIDE_2.2.0\STM32CubeIDE\plugins\com.st.stm32cube.ide.mcu.externaltools.openocd.win32_2.4.500.202604080855\tools\bin\openocd.exe"
set "SCRIPTS=D:\STM32CubeIDE_2.2.0\STM32CubeIDE\plugins\com.st.stm32cube.ide.mcu.debug.openocd_2.3.400.202606220929\resources\openocd\st_scripts"
if not exist "D:\Spark_DHT11_Web.hex" (
  echo 缺少 D:\Spark_DHT11_Web.hex
  pause
  exit /b 1
)
echo 请先拔插开发板 USB / 按复位，再运行本脚本。
"%OCD%" -s "%SCRIPTS%" ^
  -c "adapter driver cmsis-dap" ^
  -c "cmsis-dap backend hid" ^
  -c "cmsis-dap vid_pid 0xc251 0xf001" ^
  -c "transport select swd" ^
  -c "adapter speed 500" ^
  -f target/stm32f4x.cfg ^
  -c "program {D:/Spark_DHT11_Web.hex} verify reset exit"
pause
