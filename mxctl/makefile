CFLAGS = -zq -bt=dos -ms -3 -os -w4 -s
UASM = uasm64
OBJS = mxctl.obj mxcore.obj

mxctl.exe: $(OBJS)
	wlink name $@ system dos option quiet option stack=4096 file { $(OBJS) }

mxctl.obj: mxctl.c
	wcc $(CFLAGS) $[@

mxcore.obj: mxcore.asm cache.inc
	$(UASM) -q -omf -Fo=$@ $[@

clean: .SYMBOLIC
	rm -f *.obj *.exe *.err *.map
