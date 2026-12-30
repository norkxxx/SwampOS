"""OVMF USB or optical boot -> custom kernel -> RAM EXT4 -> native app -> desktop pixels.
No network, no physical disks; a failure is not a successful runtime result.
"""
import argparse, json, os, select, shutil, subprocess, tempfile, time
from live_session import login
from pathlib import Path
from ovmf_config import drives
from live_pointer_guest import check_pointer
q=shutil.which('qemu-system-x86_64')
if not q:raise SystemExit('NOT RUN: QEMU missing')
parser=argparse.ArgumentParser()
parser.add_argument('--optical',action='store_true')
parser.add_argument('--profile',choices=('desktop','classic','recovery','iommu','fullhd'),default='desktop')
args=parser.parse_args()
optical=args.optical
profile=args.profile
mode=('optical' if optical else 'usb')+('' if profile=='desktop' else '-'+profile)
media = ['-drive','if=ide,media=cdrom,format=raw,readonly=on,file=build/Farkuad-Live.iso','-boot','d'] if optical else ['-device','qemu-xhci','-drive','if=none,id=stick,format=raw,file=build/Farkuad-Live.iso,snapshot=on','-device','usb-storage,drive=stick,bootindex=1']
with tempfile.TemporaryDirectory() as td:
 qmp_path=str(Path(td,'qmp'))
 for suffix in ('.in','.out'):os.mkfifo(qmp_path+suffix)
 cmd=[q,'-machine','q35,smm=on','-cpu','qemu64','-m','256M',*drives(f'farkuad-{mode}-vars.fd',explicit_secure_boot=True),*media,'-nic','none','-display','none','-serial','stdio','-monitor','none','-qmp',f'pipe:{qmp_path}','-no-reboot','-no-shutdown']
 if profile=='iommu':
  cmd[cmd.index('-machine')+1]='pc-q35-8.2,smm=on'
  cmd[cmd.index('-m')+1]='128M'
  cmd.extend(['-device','intel-iommu'])
 log=bytearray()
 with subprocess.Popen(cmd,stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.STDOUT) as p:
  def wait(marker,start=0):
   end=time.monotonic()+80
   while marker not in log[start:]:
    if time.monotonic()>end:raise RuntimeError('missing '+repr(marker))
    if select.select([p.stdout],[],[],.2)[0]:
     b=os.read(p.stdout.fileno(),4096)
     if not b:raise RuntimeError('guest stopped')
     log.extend(b)
    if any(x in log for x in (b'_FAIL',b'KERNEL_TRAP',b'LIVE_DESKTOP_UNAVAILABLE')):raise RuntimeError('guest self-test failed')
  def command(c,marker):
   start=len(log);p.stdin.write(c+b'\n');p.stdin.flush();wait(marker,start);wait(b'swamp> ',start)
  try:
   if profile in ('classic','recovery','fullhd'):
    wait(b'Autoboot in')
    if profile in ('classic','fullhd'):
     for _ in range(4 if profile=='classic' else 3):
      mark=len(log);p.stdin.write(b'r');p.stdin.flush();wait(b'Autoboot in',mark)
    p.stdin.write({'classic':b'2','fullhd':b'1','recovery':b'3'}[profile]);p.stdin.flush()
   login(p,log,wait,root=profile!='fullhd',exercise=optical and profile=='desktop')
   if profile=='recovery':
    assert b'LIVE_SERIAL_RECOVERY' in log and b'LIVE_DESKTOP_READY' not in log
    command(b'version',b'Awakens / x86_64')
    print('PASS: UEFI serial recovery selection and kernel shell')
    raise SystemExit(0)
   for marker in (b'LIVE_DESKTOP_READY',b'VM_TEST_OK',b'USER_TEST_OK',b'STORAGE_TEST_OK',b'BOOT_OK'):assert marker in log,marker
   if profile=='iommu':
    for name in (b'xhci',b'xhci-fw',b'xhci-probe',b'iommu'):
     command(name,b'swamp> ')
    for marker in (b'[PCI revalidated]',b'xHCI CAPABILITIES',b'DMAR scope matched'):
     assert marker in log,marker
    print('PASS: Q35 xHCI PCI/firmware match, MMIO capability read and VT-d scope match')
    raise SystemExit(0)
   if profile!='fullhd':
    command(b'usbtest',b'USB_HID_TEST_OK');command(b'usb',b'Inventory only; no USB transfers');command(b'storage',b'EXT4 mounted: read-only RAM volume');command(b'run /bin/gui-demo',b'App result: 13');command(b'gui-demo',b'GUI_DEMO_OK');command(b'gui-async-test',b'GUI_ASYNC_TEST_OK');command(b'ls /bin',b'overlord-demo');command(b'run-console /bin/sdk-demo',b'SWAMP_SDK_HELLO');command(b'gpt',b'Physical disk access disabled in Live mode.');command(b'ata-info',b'Physical disk access disabled in Live mode.');command(b'run-resource-console /bin/integration-demo ext:/welcome.txt',b'App result: 0');command(b'run-resource-console /bin/resource-scan ext:/pattern.bin',b'RESOURCE_SCAN_OK bytes=0x00002328');command(b'rammkdir docs',b'OK');command(b'ramimport /welcome.txt docs/welcome.txt',b'RAMIMPORT_OK');command(b'rammv docs archive',b'OK');command(b'ramcat archive/welcome.txt',b'SwampOS Vault');command(b'ramappend archive/welcome.txt tail',b'OK');command(b'ramcat archive/welcome.txt',b'tail');command(b'ramwrite test.txt hello-swamp',b'OK');command(b'run-resource-console /bin/integration-demo ram:test.txt',b'App result: 0');command(b'run-resource /bin/integration-demo ram:test.txt',b'App result: 25');command(b'ramcp test.txt copy.txt',b'OK');command(b'rammv copy.txt final.txt',b'OK');command(b'ramcat final.txt',b'hello-swamp');command(b'ramrm final.txt',b'OK');command(b'ramcat final.txt',b'File not found')
   if profile=='desktop':
    # Windowed desktop starts in Terminal. Tab seven times to Paint, launch
    # its ring-3 client, then return to Terminal while Paint remains open.
    def start_paint(keys=b'G'):
     p.stdin.write(b'\t'*7+keys+b'\x1b');p.stdin.flush()
     command(b'gui-status',b'GUI client: active')
    def launch_and_apply(keys,policy_command,expected):
     # Prepare the line while CPU time is unconstrained. The terminal keeps
     # its input across focus changes, so only Enter follows the launch.
     start=len(log)
     p.stdin.write(policy_command+b'\t'*7+keys+b'\x1b\n');p.stdin.flush()
     wait(expected,start);wait(b'swamp> ',start)
    def await_outcome(status):
     end=time.monotonic()+10
     while time.monotonic()<end:
      start=len(log);command(b'gui-status',b'GUI client: ')
      if status in log[start:]:return
      time.sleep(.12)
     raise RuntimeError('GUI outcome missing: '+repr(status))
    start_paint()
    command(b'guard-set /bin/hello 0',b'policy updated')
    command(b'guard-set /bin/gui-demo 32',b'policy updated')
    await_outcome(b'GUI client: completed frames=24')
    launch_and_apply(b'G',b'guard-set /bin/gui-demo 0',b'policy updated')
    command(b'guard-reset /bin/gui-demo',b'policy updated')
    await_outcome(b'GUI client: revoked')
    command(b'guard-reset /bin/hello',b'policy updated')
    start_paint()
    await_outcome(b'GUI client: completed frames=24')
    for path,stopped,survivor in [
      (b'/bin/gui-demo',b'GUI client: revoked',b'Wave client: completed frames=48'),
      (b'/bin/gui-wave',b'Wave client: revoked',b'GUI client: completed frames=24')]:
     launch_and_apply(b'GB',b'guard-set '+path+b' 0',b'policy updated')
     command(b'guard-reset '+path,b'policy updated')
     await_outcome(stopped)
     await_outcome(survivor)
    launch_and_apply(b'GB',b'umount',b'Volume unmounted')
    command(b'mount-live',b'Live EXT4 mounted')
    await_outcome(b'GUI client: revoked')
    await_outcome(b'Wave client: revoked')
    start_paint(b'GB')
    await_outcome(b'GUI client: completed frames=24')
    await_outcome(b'Wave client: completed frames=48')
    print('PASS: desktop-launched ring-3 Paint client survives unrelated edits, stops on revocation and relaunches')
   with open(qmp_path+'.in','wb',buffering=0) as send,open(qmp_path+'.out','rb',buffering=0) as receive:
    def reply():
     if not select.select([receive],[],[],15)[0]:raise RuntimeError('QMP reply timeout')
     return json.loads(receive.readline())
    reply()
    def rpc(name,args=None):
     send.write(json.dumps({'execute':name,**({'arguments':args} if args else {})}).encode()+b'\n')
     while True:
      r=reply()
      if 'error' in r:raise RuntimeError(r['error'])
      if 'return' in r:return r['return']
    rpc('qmp_capabilities');time.sleep(.5)
    if profile=='fullhd':
     from live_pointer_guest import read_frame
     def take(tag):
      frame=Path(f'build/farkuad-{mode}-guest-{tag}.ppm').resolve()
      time.sleep(.8)
      rpc('screendump',{'filename':str(frame)})
      width,height,rgb=read_frame(frame)
      assert (width,height)==(1920,1080),(width,height)
      return rgb
     def send_keys(keys):
      p.stdin.write(keys);p.stdin.flush()
     assert b'Display: 1920x1080' in log
     take("desktop")
     send_keys(b'\t'*4)
     take("files")
     send_keys(b'\x1b')
     command(b'settings',b'swamp> ')
     for key,z,accent in [(b'1',4,'b5fb92'),(b'2]',5,'e6bcff'),(b'3]',6,'96eaff'),(b'4[',5,'ffcea4')]:
      send_keys(key)
      # Wait for the new scanout. The slowest firmware backends can take
      # several host refresh intervals to publish a full 1080p frame.
      x=(1920*2//z//2-320+96+143+(z-2)*60+10)*z//2
      y=(1080*2//z//2-180+30+246)*z//2
      offset=(1920*y+x)*3
      deadline=time.monotonic()+5
      while True:
       rgb=take("appearance-"+str(key[0]-48))
       if rgb[offset:offset+3]==bytes.fromhex(accent):break
       if time.monotonic()>deadline:raise AssertionError((key,x,y,rgb[offset:offset+3].hex()))
     send_keys(b'\x1b')
     command(b'display',b'scale=125%')
     start=len(log);send_keys(b'lock\n');wait(b'login: ',start)
     take('lock')
     start=len(log);send_keys(b'swamp\n');wait(b'Password: ',start)
     start=len(log);send_keys(b'password\n');wait(b'swamp> ',start)
     command(b'display',b'scale=125%')
     command(b'id',b'uid=1000(swamp)')
     import re
     command(b'swp inspect /bin/hello',b'ELF64')
     command(b'swp extract /bin/hello 1 code.bin',b'Extracted to RAM.')
     command(b'swp extract /bin/hello 1 code.bin',b'Export refused.')
     command(b'ramls',b'code.bin')
     command(b'swp inspect /pattern.bin',b'invalid or unsupported')
     print('PASS: guest file dispatch, bounded extraction, duplicate refusal and unknown input')
     from catalog_guest import exercise
     command(b'swp add hello',b'Permission denied')
     command(b'swp exec-console /pkg/linux.elf',b'Permission denied')
     start=len(log);send_keys(b'su\n');wait(b'Password: ',start)
     start=len(log);send_keys(b'password\n');wait(b'root@swamp> ',start)
     exercise(lambda c,m:command(c.encode(),m.encode()),extended=True)
     start=len(log)
     command(b'swp run linux passed-through',b'ABI Linux exit 0')
     assert b'\npassed-through\n' in log[start:].replace(b'\r',b'')
     command(b'apps',b'swamp> ')
     send_keys(b'jjv');take('apps')
     send_keys(b'\x1b\x1b')
     command(b'exit',b'Returned to swamp')
     command(b'swp run win',b'ABI Win64 exit 0')
     command(b'swp remove base',b'Permission denied')
     command(b'pause 18446744073709551616',b'Expected a positive')
     command(b'monitor',b'swamp> ')
     start=len(log)
     send_keys(b'gb\x1bps\n')
     wait(b'swamp> ',start)
     ids=re.findall(rb'pid=(\d+) gui-(?:demo|wave) running',log[start:])
     assert len(ids)==2 and ids[0]!=ids[1],log[start:]
     for pid in ids:command(b'pause '+pid,b'Client paused.')
     start=len(log);command(b'ps',b'Active clients: 2')
     frozen=re.findall(rb'pid=(\d+) gui-\w+ paused steps=(\d+)',log[start:])
     assert len(frozen)==2
     command(b'monitor',b'swamp> ')
     take('processes')
     send_keys(b'w');take('windows')
     send_keys(b'\x1b')
     start=len(log);command(b'ps',b'Active clients: 2')
     assert frozen==re.findall(rb'pid=(\d+) gui-\w+ paused steps=(\d+)',log[start:])
     command(b'kill '+ids[0],b'Client stopped.')
     command(b'kill '+ids[0],b'No matching active client.')
     command(b'resume '+ids[1],b'Client resumed.')
     command(b'kill '+ids[1],b'Client stopped.')
     command(b'ps',b'Active clients: 0')
     send_keys(b'\t\t19*23\n');take('calculator')
     send_keys(b'\x1b'+b'\t'*9+b'p');take('policy')
     print('PASS: paused two native clients, stable step counters, stale PID, resume and selective exit')
     print('PASS: 1920x1080 GOP, four theme pixels, 100/125/150 percent, lock and user session restore')
     raise SystemExit(0)
    a=Path(f'build/farkuad-{mode}-guest-terminal.ppm').resolve();b=Path(f'build/farkuad-{mode}-guest-notes.ppm').resolve()
    rpc('screendump',{'filename':str(a)});rpc('human-monitor-command',{'command-line':'sendkey tab'});time.sleep(1);rpc('screendump',{'filename':str(b)})
    assert a.read_bytes().startswith(b'P6') and b.read_bytes().startswith(b'P6') and a.read_bytes()!=b.read_bytes()
    assert len(set(a.read_bytes()))>8
    if profile=='classic':
     from live_pointer_guest import read_frame
     assert b'Display: 1024x768' in log and read_frame(a)[:2]==(1024,768)
     print('PASS: UEFI R selector and real 1024x768 classic framebuffer')
     assert b'PS2_MOUSE_DISABLED_OR_UNAVAILABLE' in log
    else:
     assert b'PS2_MOUSE_ACK' in log
     check_pointer(rpc,td,launcher=Path(f'build/farkuad-{mode}-guest-launcher.ppm').resolve())
     p.stdin.write(b'\x1b'+b'\t'*7);p.stdin.flush()
     frame=Path(f'build/farkuad-{mode}-guest-dual.ppm').resolve()
     from live_pointer_guest import read_frame
     colors=['0b1912','9bd6a7','5184aa','e6c690','d88b8b','e3f5e8']
     def panes_match():
      rpc('screendump',{'filename':str(frame)})
      width,height,rgb=read_frame(frame)
      scale=2 if width>=1280 and height>=720 else 1
      for row in range(12):
       y=row*8//12
       for col in range(24):
        x=(col%12)*16//12
        if col<12:
         ink=1 if x in (0,15) or y in (0,7) else (x+y+23+2)%5+1
        else:
         slope=(x+47)%14
         ink=5 if y==min(slope,14-slope) else 1
        px=(width//scale-640)//2*scale+(132+10*col+5)*scale
        py=(height//scale-360)//2*scale+(107+10*row+5)*scale
        offset=3*(width*py+px)
        if rgb[offset:offset+3]!=bytes.fromhex(colors[ink]):return False
      return True
     until=time.monotonic()+5
     while not panes_match():
      if time.monotonic()>until:raise AssertionError('two-client framebuffer mismatch')
      time.sleep(.1)
     print('PASS: both ring-3 clients, selective revocation in both directions, remount, 288 final framebuffer cells')

   print(f'PASS: {mode} UEFI kernel boot, framebuffer, RAM EXT4, native ELF, physical-disk denial and PS/2 desktop navigation')
  finally:
   p.kill();p.wait();Path(f'build/farkuad-{mode}-guest.log').write_bytes(log)
