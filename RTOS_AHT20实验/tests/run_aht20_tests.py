"""在Windows上编译运行同一份AHT20驱动，以脚本总线检查命令顺序和数据解码。"""
from pathlib import Path
import json
import subprocess

root = Path(__file__).resolve().parents[1]
build = root / 'tests/build_aht20'
build.mkdir(exist_ok=True)
base = Path(r'C:/Program Files (x86)/Microsoft Visual Studio/2022/BuildTools/VC/Tools/MSVC')
vc = sorted(base.iterdir())[-1]
sdk = Path(r'C:/Program Files (x86)/Windows Kits/10')
version = sorted((sdk / 'Include').iterdir())[-1].name
compiler = vc / 'bin/Hostx64/x64/cl.exe'
includes = [root / 'tests/fake', root / 'Common/Inc', vc / 'include']
includes += [sdk / 'Include' / version / name for name in ['ucrt', 'shared', 'um']]
libs = [vc / 'lib/x64'] + [sdk / 'Lib' / version / name / 'x64' for name in ['ucrt', 'um']]
exe = build / 'test_aht20.exe'
args = [str(compiler), '/nologo', '/W4', '/WX', '/utf-8', '/D_CRT_SECURE_NO_WARNINGS']
args += ['/I' + str(path) for path in includes]
args += [str(root / 'Common/Src/aht20.c'), str(root / 'tests/test_aht20.c'), '/Fe:' + str(exe)]
args += ['/link'] + ['/LIBPATH:' + str(path) for path in libs]
compile_result = subprocess.run(args, cwd=build, capture_output=True)
(build / 'compile.log').write_bytes(compile_result.stdout + compile_result.stderr)
if compile_result.returncode:
    raise RuntimeError((compile_result.stdout + compile_result.stderr).decode('utf-8', errors='replace'))
result = subprocess.run([str(exe)], cwd=build, capture_output=True, check=True)
output = result.stdout.decode('ascii').replace('\r\n', '\n')
(build / 'test_output.txt').write_text(output, encoding='utf-8')
cases = [line[5:] for line in output.splitlines() if line.startswith('PASS ')]
summary = {'driver': 'Common/Src/aht20.c', 'method': 'Native C driver + scripted fake I2C BSP',
           'passed': len(cases), 'cases': cases,
           'datasheet': 'Aosong AHT20 product manual V1.2, section 5.4',
           'datasheet_url': 'https://www.aosong.com/userfiles/files/media/AHT20产品手册%20A4%2020201222.pdf',
           'compiler_checks': 'MSVC /W4 /WX',
           'hardware_measurement': False}
(build / 'results.json').write_text(json.dumps(summary, ensure_ascii=False, indent=2), encoding='utf-8')
print(output)
