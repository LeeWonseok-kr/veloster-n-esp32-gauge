from pathlib import Path
import os,subprocess,tempfile,shutil
here=Path(__file__).resolve().parent;root=here.parents[1];old=here.parent/'obd_gauge_drive_v8_8'
cc=root/'work/toolchains/w64devkit/bin/g++.exe'
if not cc.exists():
    cc=Path(shutil.which(os.environ.get("CXX","g++")) or "g++")
env=os.environ.copy();env['PATH']=str(cc.parent)+os.pathsep+env.get('PATH','')
with tempfile.TemporaryDirectory(prefix='power-control-') as tmp:
    exe=Path(tmp)/'control.exe'
    args=[str(cc),'-std=c++17','-Wall','-Wextra','-Werror','-DGAUGE_STARTUP_SWEEP_SCALE=3','-DGAUGE_STARTUP_WAIT_DATA=1','-DGAUGE_LED_CONTROL=1','-DGAUGE_NO_SLEEP_CEREMONY=1','-DGAUGE_CONTINUOUS=1','-DGAUGE_DRIVE_UI=1','-DGAUGE_PAIR_CONTINUOUS=1','-DGAUGE_REQUEST_HZ=20','-DGAUGE_SHIFT_RPM=6900','-DGAUGE_RPM_ANIMATION=1','-DGAUGE_MOVING_GEAR=1']
    for path in (old/'test_support',root/'include',root/'src',root/'lib/GaugeCore/src'):args+=['-I',str(path)]
    subprocess.run(args+[str(here/'test_hud.cpp'),str(old/'src/tft_dashboard.cpp'),'-o',str(exe)],env=env,check=True)
    subprocess.run([str(exe)],env=env,check=True)
