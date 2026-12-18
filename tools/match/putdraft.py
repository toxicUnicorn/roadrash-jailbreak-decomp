"""putdraft.py SRC FUNC "note EN" "note UK": replaces the draft body (stays NON_MATCHING) with local/dt/hw/FUNC.c and adds a dated note above"""
import sys,re; sys.path.insert(0,'tools'); import vt
src,f,en,uk=sys.argv[1:5]; s=open(src,encoding='utf-8',newline='').read(); a,b=vt.find_def(s,f)
s=s[:a]+'// '+en+'\n// '+uk+'\n'+open('local/dt/hw/%s.c'%f,encoding='utf-8').read().strip('\n')+'\n'+s[b:]
open(src,'w',encoding='utf-8',newline='').write(s)
