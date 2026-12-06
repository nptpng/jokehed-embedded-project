@echo off
REM DayDial MQTT broker (amqtt). Keep this window open during tests. Ctrl+C = stop.
cd /d "%~dp0"
if not exist passwd (
  echo No passwd file. Run first:  python make_passwd.py
  pause
  exit /b 1
)
title DayDial broker :1883
python -m amqtt.scripts.broker_script -c broker.yaml
pause
