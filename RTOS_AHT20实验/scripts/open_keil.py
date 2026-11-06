"""按编号打开工程，只启动编辑器，不自动下载或烧录。"""
from pathlib import Path
import os
import subprocess
import sys

root = Path(__file__).resolve().parents[1]
projects = ['01_UCOS_ThreeTasks', '02_AHT20_Polling', '03_UCOS_AHT20']
name = projects[int(sys.argv[1]) - 1]
project = root / '工程代码' / name / (name + '.uvprojx')
keil = Path('C:/Keil_v5/UV4/UV4.exe')
if keil.is_file():
    subprocess.Popen([str(keil), str(project)], cwd=str(project.parent))
else:
    os.startfile(project)
