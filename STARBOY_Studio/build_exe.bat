@echo off
python -m pip install -r requirements.txt
python -m pip install pyinstaller
pyinstaller --onefile --windowed --name STARBOY_Studio starboy_studio.py
pause
