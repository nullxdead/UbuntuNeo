import plistlib, subprocess, json
def node(name):
    return plistlib.loads(subprocess.check_output(
        ['ioreg','-a','-p','IODeviceTree','-r','-n',name,'-d','1']))[0]
def num(n,key):
    return int.from_bytes(n[key],'little')
def ident(n):
    return n['compatible'].split(b'\0')[0].decode()
a=node('aic')
facts=dict(board=ident(node('device-tree')),soc=ident(node('arm-io')),controller=ident(a),
           cap=num(a,'cap0-offset'),maximum=num(a,'maxnumirq-offset'),event=num(a,'aic-iack-offset'))
print(json.dumps(facts,indent=2))
if facts != dict(board='J700AP',soc='arm-io,t8140',controller='aic,3',cap=4,maximum=12,event=262144):
    raise SystemExit('Unexpected ADT')
