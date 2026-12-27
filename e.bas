10 rem 192 digits of e by spigot
20 dim a(200)
30 for i=3 to 200
40 a(i)=1
50 next i
60 a(2)=2 : a(1)=0 : x=0
70 for h=199 to 9 step -1
80 for i=h to 1 step -1
90 q=x/i
100 a(i+1)=x-q*i
110 x=10*a(i)+q
120 next i
130 print x;
140 next h
150 print
160 end
run
