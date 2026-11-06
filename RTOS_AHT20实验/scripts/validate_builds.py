from pathlib import Path
import json
import re
import subprocess
import sys

root=Path(__file__).resolve().parents[1]
result={}
for name in ['01_UCOS_ThreeTasks','02_AHT20_Polling','03_UCOS_AHT20']:
    folder=root/'工程代码'/name
    gcc=subprocess.run([sys.executable,str(root/'scripts/build.py'),'--project',name],
                        capture_output=True,text=True,encoding='utf-8',errors='replace')
    (root/'过程记录'/f'{name}_GCC.log').write_text(gcc.stdout+gcc.stderr,encoding='utf-8')
    assert gcc.returncode==0,(gcc.stdout+gcc.stderr)[-2000:]
    size=re.search(r'\n\s*(\d+)\s+(\d+)\s+(\d+)\s+',gcc.stdout)
    assert size
    log=root/'过程记录'/f'{name}_Keil.log'
    keil=subprocess.run([r'C:\Keil_v5\UV4\UV4.exe','-r',str(folder/(name+'.uvprojx')),
                         '-j0','-o',str(log)],timeout=120)
    raw=log.read_bytes()
    try: text=raw.decode('utf-8-sig')
    except UnicodeDecodeError: text=raw.decode('gb18030',errors='replace')
    assert keil.returncode==0 and '0 Error(s), 0 Warning(s)' in text,text[-3000:]
    arm=re.search(r'Code=(\d+) RO-data=(\d+) RW-data=(\d+) ZI-data=(\d+)',text)
    assert arm
    result[name]={'GCC':dict(zip(['text','data','bss'],map(int,size.groups()))),
                  'Keil':dict(zip(['code','ro','rw','zi'],map(int,arm.groups()))),
                  'errors':0,'warnings':0}
    assert int(arm[1])+int(arm[2])+int(arm[3])<65536
    assert int(arm[3])+int(arm[4])<20480
    print(name,json.dumps(result[name]),flush=True)
(root/'过程记录/编译结果.json').write_text(json.dumps(result,indent=2),encoding='utf-8')
