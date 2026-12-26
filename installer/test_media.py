"""Integration test with an existing ADK folder on APFS. Corrupt only clones."""
import pathlib, subprocess, tempfile, sys, struct
root=pathlib.Path(sys.argv[1]).resolve()
exe='build/WinNeo Installer.app/Contents/MacOS/WinNeo'
with tempfile.TemporaryDirectory(dir='build') as tmp:
    dst=pathlib.Path(tmp)/'media'
    subprocess.run(['cp','-cR',str(root),str(dst)],check=True)
    def check(ok):
        r=subprocess.run([exe,'--stage',str(dst)],capture_output=True,text=True)
        if (r.returncode==0)!=ok:raise RuntimeError(r.stdout)
        print(r.stdout.strip())
    for key in ['Boot/boot.sdi','EFI/Microsoft/Boot/BCD','EFI/Microsoft/Boot/bootmgfw.efi','sources/boot.wim']:
        with (dst/key).open('r+b') as f:
            before=f.read(1)
            f.seek(0);f.write(b'!');f.flush()
            check(False)
            f.seek(0);f.write(before)
    with (dst/'sources/boot.wim').open('r+b') as f:
        f.seek(80);off=struct.unpack('<Q',f.read(8))[0]
        f.seek(off);p=f.read(65536).index('<ARCH>12'.encode('utf-16le'))+off+12
        f.seek(p);f.write(b'9\0');f.flush()
        check(False)
        f.seek(p);f.write(b'1\0')
    check(True)
    check(False)
