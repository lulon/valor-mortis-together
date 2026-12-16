@echo off
cd /d "%~dp0"
set "VMCOOP_ROLE=client"
start "" "ValorMortis-Win64-Shipping.exe" 127.0.0.1
