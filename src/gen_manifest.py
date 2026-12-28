# Turns manifest.csv into a C string so the exe carries its own list.
import sys
src=open(sys.argv[1],'rb').read()
print('/* generated from manifest.csv by build.sh, do not edit */\nstatic const char MANIFEST[] =')
for line in src.split(b'\n'):
    if line: print('"'+''.join('\\%03o'%b if b>127 or b in (34,92,63) or b<32 else chr(b) for b in line+b'\n')+'"')
print(';')
