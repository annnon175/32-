"""执行同一份应用和真实uC/OS内核，生成可回放的任务记录。"""
from pathlib import Path
import json
import re
import shutil
import subprocess

root = Path(__file__).resolve().parents[1]
gcc = shutil.which('arm-none-eabi-gcc')
if not gcc:
    candidates = sorted(Path('C:/Program Files (x86)/Arm GNU Toolchain arm-none-eabi').glob('*/bin/arm-none-eabi-gcc.exe'))
    if candidates: gcc = str(candidates[-1])
qemu = Path('E:/Tools/qemu-arm/qemu-system-arm.exe')
assert gcc and qemu.exists(), 'Arm GNU Toolchain and QEMU ARM are required'
out = root/'电脑执行/build'
out.mkdir(parents=True,exist_ok=True)
linker = (root/'Common/linker/STM32F103C8T6_FLASH.ld').read_text()
linker = linker.replace('0x08000000','0x00000000')
(out/'qemu.ld').write_text(linker)
summary = {}
for mode,name in [(1,'01_UCOS_ThreeTasks'),(2,'02_AHT20_Polling'),(3,'03_UCOS_AHT20')]:
    info=json.loads((root/'工程代码'/name/'sources.json').read_text(encoding='utf-8'))
    sources=[p for p in info['sources'] if '/Drivers/' not in p and not p.endswith(('board_stm32.c','system_stm32f1xx.c'))]
    sources += ['电脑执行/board_qemu.c']+info['assembly']
    flags=['-mcpu=cortex-m3','-mthumb','-Os','-g3','-ffunction-sections','-fdata-sections',
           '-Wall','-Wextra','-Werror','-Wno-unused-parameter','-DLAB_MODE='+str(mode)]
    # 独立轮询版也复用os.h中的数据类型，但不链接、不启动内核。
    includes=info['includes']+['Common/Middlewares/uC-OS3/Source','Common/Middlewares/uC-OS3/Port/GNU',
                              'Common/Middlewares/uC-CPU','Common/Middlewares/uC-CPU/Port/GNU','Common/Middlewares/uC-LIB']
    flags += ['-I'+str(root/p) for p in includes]
    objects=[]
    for i,path in enumerate(sources):
        obj=out/f'mode{mode}_{i}.o'
        asm=['-x','assembler-with-cpp'] if Path(path).suffix.lower() in ('.s','.asm') else []
        subprocess.run([gcc,*flags,*asm,'-c',str(root/path),'-o',str(obj)],check=True)
        objects.append(str(obj))
    elf=out/f'mode{mode}.elf'
    subprocess.run([gcc,'-mcpu=cortex-m3','-mthumb','-nostartfiles','--specs=nano.specs',
                    '--specs=nosys.specs','-T'+str(out/'qemu.ld'),'-Wl,--gc-sections',
                    *objects,'-o',str(elf)],check=True)
    # Windows版QEMU的文件接口对中文路径有限制，执行副本放到工具旁的ASCII目录。
    run=qemu.parent/'lab-run'
    run.mkdir(exist_ok=True)
    runtime_elf=run/f'mode{mode}.elf'
    shutil.copy2(elf,runtime_elf)
    cmd=[str(qemu),'-M','mps2-an385','-nographic','-monitor','none','-serial','none',
         '-semihosting-config','enable=on,target=native','-icount','shift=3,sleep=off',
         '-kernel',str(runtime_elf)]
    result=subprocess.run(cmd,stdout=subprocess.PIPE,stderr=subprocess.PIPE,timeout=30)
    log=(result.stdout+result.stderr).decode('gbk',errors='strict')
    (root/'过程记录'/f'QEMU_mode{mode}.log').write_text(log,encoding='utf-8')
    assert result.returncode==0 and 'PANIC' not in log, log[-3000:]
    events=[]
    for line in log.splitlines():
        event=re.fullmatch(r'E (\d+) LED ([12]) ([01])',line)
        if event: events.append({'ms':int(event[1]),'kind':'led','led':int(event[2]),'on':event[3]=='1'})
        uart=re.match(r'U (\d+) (.*)',line)
        if uart:
            events.append({'ms':int(uart[1]),'kind':'uart','text':uart[2]})
            data=re.search(r'T=(-?\d+\.\d+) C, RH=(\d+\.\d+) %',uart[2])
            if data: events.append({'ms':int(uart[1]),'kind':'sensor','temperature':float(data[1]),'humidity':float(data[2])})
    for led,interval in [(1,500),(2,1500)]:
        stamps=[e['ms'] for e in events if e['kind']=='led' and e['led']==led]
        assert mode==2 or (len(stamps)>5 and all(b-a==interval for a,b in zip(stamps,stamps[1:]))), stamps
    uart_times=[e['ms'] for e in events if e['kind']=='uart']
    assert len(uart_times)==6 and all(b-a==2000 for a,b in zip(uart_times,uart_times[1:])), uart_times
    if mode==1: assert all('hello uC/OS! 欢迎来到RTOS多任务环境！' in e['text'] for e in events if e['kind']=='uart')
    else: assert len([e for e in events if e['kind']=='sensor'])==6
    source='uC/OS-III Cortex-M3 QEMU' if mode!=2 else 'Cortex-M3 QEMU polling, software sensor'
    trace={'source':source,'sensor_source':'software AHT20 frames, not hardware','events':events}
    (root/'电脑演示'/f'trace_mode{mode}.json').write_text(json.dumps(trace,ensure_ascii=False,indent=2),encoding='utf-8')
    summary[str(mode)]={'events':len(events),'uart_ms':uart_times,'led_period_ms':[1000,3000] if mode!=2 else [],'passed':True}
    print('Mode',mode,'passed; UART ms:',uart_times,flush=True)
(root/'过程记录/QEMU验证.json').write_text(json.dumps(summary,indent=2),encoding='utf-8')
