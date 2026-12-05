@echo off
rem Start yolo_bridge + pc_watcher (put a shortcut to this file in shell:startup to run at login)
cd /d "%~dp0.."
start "yolo_bridge" /min python laptop\yolo_bridge.py
start "pc_watcher" /min python tools\pc_watcher.py
