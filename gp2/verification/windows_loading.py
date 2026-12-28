import sys,time,os
phase,menu,kind,number=sys.argv[1:]
if phase=='long':
 print('x'*20000,flush=True);time.sleep(30)
elif phase=='bad':
 print('error fixture-error',flush=True);sys.exit(7)
elif phase=='relative':print('ready relative/path',flush=True)
elif phase=='partial':print('ready '+menu,end='',flush=True)
else:
 sys.stdout.write('sta');sys.stdout.flush();time.sleep(.03)
 print('ge 2',flush=True);time.sleep(.03)
 print('ready '+os.path.abspath(menu),flush=True)
