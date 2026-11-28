@echo off
REM compilar en Windows con MinGW (gcc tiene que estar en el PATH)

set NUCLEO=src\plataforma.c src\protocolo.c src\conexion.c src\aplicacion.c
set OPC=-std=c99 -Wall -O2 -Isrc

gcc %OPC% -o obs.exe      src\obs.c %NUCLEO% -lws2_32 || goto error
gcc %OPC% -o chat_tcp.exe    fase2_sockets\chat_tcp.c src\plataforma.c -lws2_32 || goto error
gcc %OPC% -o test_obs.exe     pruebas\pruebas.c %NUCLEO% -lws2_32 || goto error
gcc %OPC% -o experimento.exe pruebas\experimento.c %NUCLEO% -lws2_32 || goto error

echo.
echo Compilado
goto fin

:error
echo.
echo Error al compilar

:fin
pause
