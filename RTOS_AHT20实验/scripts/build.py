from pathlib import Path
import argparse
import json
import shutil
import subprocess

ROOT = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser()
parser.add_argument('--project',required=True)
args = parser.parse_args()
project = ROOT / '工程代码' / args.project
info = json.loads((project/'sources.json').read_text(encoding='utf-8'))
out = project/'build'
out.mkdir(exist_ok=True)
gcc = shutil.which('arm-none-eabi-gcc')
if not gcc:
    candidates = sorted(Path('C:/Program Files (x86)/Arm GNU Toolchain arm-none-eabi').glob('*/bin/arm-none-eabi-gcc.exe'))
    if candidates:
        gcc = str(candidates[-1])
assert gcc, 'Install Arm GNU Toolchain and add its bin folder to PATH'
tool_bin = Path(gcc).parent
flags = ['-mcpu=cortex-m3','-mthumb','-std=c99','-Os','-g3','-ffunction-sections',
         '-fdata-sections','-Wall','-Wextra','-Werror','-Wno-unused-parameter',
         '-DSTM32F103xB','-DUSE_HAL_DRIVER','-DLAB_MODE='+str(info['mode'])]
flags += ['-I'+str(ROOT/path) for path in info['includes']]
objects = []
for i, path in enumerate(info['sources']+info['assembly']):
    obj = out / (str(i)+'_'+Path(path).stem+'.o')
    options = ['-x','assembler-with-cpp'] if Path(path).suffix.lower() in ('.s','.asm') else []
    subprocess.run([gcc,*flags,*options,'-c',str(ROOT/path),'-o',str(obj)],check=True)
    objects.append(str(obj))
elf = out/(args.project+'.elf')
subprocess.run([gcc,'-mcpu=cortex-m3','-mthumb','-nostartfiles','--specs=nano.specs',
                '--specs=nosys.specs','-T'+str(ROOT/'Common/linker/STM32F103C8T6_FLASH.ld'),
                '-Wl,--gc-sections','-Wl,-Map='+str(out/(args.project+'.map')),
                *objects,'-o',str(elf)],check=True)
for fmt,suffix in [('ihex','.hex'),('binary','.bin')]:
    subprocess.run([str(tool_bin/'arm-none-eabi-objcopy.exe'),'-O',fmt,str(elf),str(out/(args.project+suffix))],check=True)
print(subprocess.check_output([str(tool_bin/'arm-none-eabi-size.exe'),str(elf)],text=True))
