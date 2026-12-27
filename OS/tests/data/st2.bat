@cd s
@del f1?.txt
@ren f20.txt neu.txt
@md u
@mv neu.txt u
@copy f3*.txt u
@echo angehaengt >> f5.txt
@dir > \liste.txt
@copy \gross.txt u\g.txt
@del u\f33.txt
@rd u
@cd ..
@copy s\u\g.txt g2.txt
@ren s\u unter
@df > df.txt
@attrib +r g2.txt
@del g2.txt
@cd s\unter
@echo FERTIG
