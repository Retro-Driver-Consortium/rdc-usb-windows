"""Generate COMMAND.COM and cmd guest procedures from the same plan."""
# Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.

import os
import plan as p


def generate(system, kind, guest_dir):
    if kind == 'x50uasp':
        import uasp
        return uasp.script(), {}
    nine = system in ('98se', 'me')
    names = p.plan(system, kind)
    lines = ['@echo off', 'set XC=%1']
    if not nine:
        lines += ['setlocal EnableExtensions', 'set XL=C:\\E0']
    lines += ['if exist C:\\E0\\XDONE.ON goto already']
    for i in reversed(range(len(names))):
        lines += ['if exist C:\\E0\\X%02d.ON goto leg%d' % (i + 1, i)]
    if p.xp_pirq(system, kind):
        lines += [r'if exist C:\E0\XTRIED.ON goto off',
                  'set XI=install', r'set XF=C:\E0\INSTALL',
                  r'if not exist C:\E0\XRETRY.ON goto install',
                  r'ren C:\E0\XRETRY.ON XTRIED.ON',
                  r'if not exist C:\E0\XTRIED.ON goto off',
                  'set XI=install-retry', r'set XF=C:\E0\INST2',
                  ':install',
                  'echo E0 PHASE 1 %XI%>COM1',
                  r'ver>C:\E0\VER.TXT',
                  r'if "%XI%"=="install" call %XC%:\E0SEND.BAT ver C:\E0\VER.TXT',
                  'if "%XI%"=="install" echo E0 WANT quiet>COM1',
                  'ping -n 91 127.0.0.1 >NUL',
                  r'%XC%:\PKG\TOOLS\RDCUINST\RDCUINST.EXE /yes /nopause /notray /log %XF%.LOG>%XF%.TXT',
                  r'call %XC%:\E0EXIT.BAT %XI% save',
                  r'call %XC%:\E0SEND.BAT %XI% %XF%.LOG',
                  r'call %XC%:\E0SEND.BAT %XI%-out %XF%.TXT',
                  'if "%XRC%"=="0" goto installed',
                  'if "%XRC%"=="3" goto installed',
                  'if "%XI%"=="install-retry" goto off',
                  'if not "%XRC%"=="4" goto off',
                  r'echo x>C:\E0\XRETRY.ON',
                  r'if not exist C:\E0\XRETRY.ON goto off',
                  'echo E0 RESTART install>COM1',
                  'echo E0 POWEROFF>COM1',
                  'shutdown -r -f -t 0',
                  'goto :eof',
                  ':installed', r'echo x>C:\E0\X01.ON', 'goto off']
    else:
        lines += ['echo E0 PHASE 1 install>COM1',
                  r'ver>C:\E0\VER.TXT',
                  r'call %XC%:\E0SEND.BAT ver C:\E0\VER.TXT',
                  'echo E0 WANT quiet>COM1',
                  ('choice /c:x /t:x,30 /n >NUL' if nine else 'ping -n 91 127.0.0.1 >NUL'),
                  r'%XC%:\PKG\TOOLS\RDCUINST\RDCUINST.EXE /yes /nopause /notray /log C:\E0\INSTALL.LOG>C:\E0\INSTALL.TXT',
                  r'call %XC%:\E0EXIT.BAT install',
                  r'call %XC%:\E0SEND.BAT install C:\E0\INSTALL.LOG',
                  r'call %XC%:\E0SEND.BAT install-out C:\E0\INSTALL.TXT',
                  r'echo x>C:\E0\X01.ON', 'goto off']
    if kind in ('ehci', 'mixed'):
        flag = ' /ehci' if nine else ' /noehci'
        lines = [v.replace(' /yes /nopause', flag + ' /yes /nopause') for v in lines]
        if not nine and system != '7':
            at = lines.index('call %XC%:\\E0EXIT.BAT install')
            lines[at + 1:at + 1] = [
                r'%XC%:\RDCUDEV.EXE havedisk %XC%:\PKG\NT-X86\RDCUEHCI.INF "PCI\VEN_8086&DEV_293A">C:\E0\EHCI.TXT',
                r'call %XC%:\E0EXIT.BAT ehci-havedisk',
                r'call %XC%:\E0SEND.BAT ehci-havedisk C:\E0\EHCI.TXT']
    outputs = {}
    counter = [0]

    def emit(s):
        lines.append(s)

    def nap(seconds):
        if nine:
            # CHOICE's timer is wall-clock time, with no console input.
            for n in range(0, seconds, 60):
                emit('choice /c:x /t:x,%d /n >NUL' % min(60, seconds - n))
        else:
            emit('ping -n %d 127.0.0.1 >NUL' % (seconds + 1))

    def snap(tag):
        emit('%XC%:\\E0CM.EXE tree>C:\\E0\\TREE.TXT')
        emit('call %%XC%%:\\E0SEND.BAT tree-%s C:\\E0\\TREE.TXT' % tag)

    def cm(op, ctrl, tag):
        emit('"%%XC%%:\\E0CM.EXE" %s "%s">C:\\E0\\CM.TXT' % (op, p.pci(ctrl, kind, system)))
        emit('call %XC%:\\E0EXIT.BAT ' + tag)
        emit('call %%XC%%:\\E0SEND.BAT %s C:\\E0\\CM.TXT' % tag)

    def plug(dev):
        emit('echo E0 WANT plug %s>COM1' % dev)
        nap(50)

    def unplug(dev):
        emit('echo E0 WANT unplug %s>COM1' % dev)
        nap(8)

    def kbd(tag):
        if nine:
            emit('call %XC%:\\E0WKBD.BAT ' + tag)
        else:
            emit('call :kbd ' + tag)

    def mouse(tag):
        emit('echo E0 WANT move %s>COM1' % tag)
        nap(15)

    def stick(tag):
        counter[0] += 1
        filename = 'R%02d.BIN' % counter[0]
        outputs[tag] = filename
        if nine:
            emit('call %%XC%%:\\E0STICK.BAT %s %s %s' % (tag, 'x' * 24, filename))
        else:
            emit('call :stick %s 240 %s' % (tag, filename))

    def audio(tag):
        # The host brackets the WAV capture; a tone in another phase
        # cannot rescue a silent device here.
        emit('echo E0 AUDIO %s begin>COM1' % tag)
        nap(5)
        emit('cscript //nologo %XC%:\\MPLAY.VBS %XC%:\\E0DATA\\TONE.WAV 8>C:\\E0\\PLAY.TXT')
        emit('call %XC%:\\E0EXIT.BAT ' + tag + '-play')
        nap(8)
        emit('echo E0 AUDIO %s end>COM1' % tag)

    def report(tag):
        emit('if exist C:\\E0\\REP.TXT del C:\\E0\\REP.TXT')
        emit(('start /w ' if nine else 'start "" /wait ') + '%XC%:\\RDCUTR32.EXE /report C:\\E0\\REP.TXT')
        emit('call %XC%:\\E0EXIT.BAT report-' + tag)
        emit('call %%XC%%:\\E0SEND.BAT report-%s C:\\E0\\REP.TXT' % tag)

    for i, name in enumerate(names):
        emit(':leg%d' % i)
        emit('echo E0 PHASE 2 read>COM1')
        emit('echo E0 LEG %s begin>COM1' % name)
        # Exports expose the actual bound service/software key, not
        # just the installer's exit or the presence of a driver file.
        enum = r'HKEY_LOCAL_MACHINE\Enum\PCI' if nine else r'HKEY_LOCAL_MACHINE\SYSTEM\CurrentControlSet\Enum\PCI'
        cls = (r'HKEY_LOCAL_MACHINE\System\CurrentControlSet\Services\Class\USB' if nine else
               r'HKEY_LOCAL_MACHINE\SYSTEM\CurrentControlSet\Control\Class\{36FC9E60-C465-11CF-8056-444553540000}')
        for what, key in (('enum', enum), ('class', cls)):
            emit('if exist C:\\E0\\BIND.REG del C:\\E0\\BIND.REG')
            emit(('start /w regedit' if nine else 'regedit') + ' /e C:\\E0\\BIND.REG "%s"' % key)
            emit('call %%XC%%:\\E0SEND.BAT %s-%s C:\\E0\\BIND.REG' % (name, what))
            emit('del C:\\E0\\BIND.REG')
        if name in ('x11psi', 'x12pirq', 'x12pirqoff'):
            plug('stick')
            stick(name + '-plugged')
            if name.startswith('x12'):
                plug('mouse')
                mouse(name + '-plugged')
            snap(name + '-plugged')
            report(name + '-plugged')
        elif name == 'x13vl805':
            for dev in ('hub', 'hkbd', 'hmouse'):
                plug(dev)
            kbd(name + '-hub')
            mouse(name + '-hub')
            snap(name + '-hub')
            report(name + '-hub')
        elif name == 'x14uac':
            plug('audio')
            emit('echo E0 AUDIO x14uac-playing begin>COM1')
            nap(5)
            emit(r'cscript //nologo %XC%:\MPLAY.VBS %XC%:\E0DATA\TONE.WAV 60>C:\E0\PLAY.TXT')
            emit(r'call %XC%:\E0EXIT.BAT x14uac-playing-play')
            emit('echo E0 AUDIO x14uac-playing end>COM1')
            emit(r'sc query usbaudio>C:\E0\UAC.TXT')
            emit(r'call %XC%:\E0SEND.BAT x14uac-usbaudio C:\E0\UAC.TXT')
            snap(name + '-playing')
            report(name + '-playing')
        elif name == 'x05idle':
            snap(name + '-idle')
            emit('echo E0 IDLE begin>COM1')
            nap(300)
            emit('echo E0 IDLE end>COM1')
            plug('stick')
            stick(name + '-plugged')
            snap(name + '-plugged')
        elif name == 'x06fs':
            plug('kbd')
            kbd(name + '-root')
            snap(name + '-root')
            unplug('kbd')
            plug('hub')
            plug('hkbd')
            plug('hmouse')
            kbd(name + '-hub')
            mouse(name + '-hub')
            snap(name + '-hub')
            unplug('hkbd')
            unplug('hmouse')
            plug('nhub')
            plug('nkbd')
            plug('nmouse')
            kbd(name + '-nested')
            mouse(name + '-nested')
            snap(name + '-nested')
        elif name == 'x04xp':
            plug('stick')
            plug('audio')
            stick(name + '-first')
            audio(name + '-first')
            snap(name + '-first')
            unplug('audio')
            unplug('stick')
            nap(30)
            plug('stick')
            plug('audio')
            stick(name + '-replug')
            audio(name + '-replug')
            snap(name + '-replug')
        elif name in ('x07ena', 'x09reen'):
            if name == 'x07ena':
                if kind == 'uhci':
                    plug('hub')
                for dev in ('kbd', 'stick', 'audio'):
                    plug(dev)
                stick(name + '-before')
                kbd(name + '-before')
                audio(name + '-before')
            else:
                plug('mouse')
                # 9x may still be walking the new mouse's install wizard
                # at the end of the ordinary 50 s plug delay.
                nap(90)
                mouse(name + '-before')
            snap(name + '-before')
            for ctrl in p.controllers(kind, system):
                cm('disable', ctrl, name + '-disable-' + ctrl)
            nap(30)
            snap(name + '-disabled')
            for ctrl in p.controllers(kind, system):
                cm('enable', ctrl, name + '-enable-' + ctrl)
            nap(90)
            if name == 'x07ena':
                stick(name + '-after')
                kbd(name + '-after')
                audio(name + '-after')
            else:
                mouse(name + '-after')
            snap(name + '-after')
        elif name == 'x20hcd':
            snap(name + '-before')
            report(name + '-before')
            cm('disable', 'ehci', name + '-disable-ehci')
            snap(name + '-disabled')
            cm('disable', 'xhci', name + '-restart-disable')
            snap(name + '-restarted')
            cm('enable', 'xhci', name + '-restart-enable')
            cm('enable', 'ehci', name + '-enable-ehci')
            nap(90)
            snap(name + '-after')
            report(name + '-after')
        emit('echo E0 LEG %s end>COM1' % name)
        if i + 1 < len(names):
            emit('echo x>C:\\E0\\X%02d.ON' % (i + 2))
            emit('del C:\\E0\\X%02d.ON' % (i + 1))
        else:
            emit('echo x>C:\\E0\\XDONE.ON')
            emit('echo E0 END>COM1')
        emit('goto off')
    emit(':already')
    emit('echo E0 END already>COM1')
    emit(':off')
    emit('echo E0 POWEROFF>COM1')
    if nine:
        emit('rundll32.exe shell32.dll,SHExitWindowsEx 5')
        emit('goto end')
    else:
        emit('if exist %SystemRoot%\\system32\\shutdown.exe shutdown -s -f -t 0')
        emit('if not exist %SystemRoot%\\system32\\shutdown.exe cscript //nologo C:\\E0\\E0OFF.VBS')
        emit('goto :eof')
        # Use the existing matrix's functional helpers, byte for byte.
        with open(os.path.join(guest_dir, 'E0LEG.CMD'), encoding='ascii') as f:
            helper = f.read()
        emit(helper[helper.index('\n:kbd\n'):helper.index('\n:again\n')])
    emit(':end')
    text = '\n'.join(lines).replace('\r\n', '\n') + '\n'
    return text.replace('\n', '\r\n'), outputs
