10 rem pack 15 odd numbers per word
20 dim f(547),m(15)
30 m(1)=1
40 for i=2 to 15
50 m(i)=m(i-1)*2
60 next i
70 for t=1 to 10
80 for i=1 to 547
90 f(i)=0
100 next i
110 c=8191
120 for p=3 to 127 step 2
130 k=(p-3)/2
140 if (f(k/15+1)/m((k mod 15)+1)) mod 2 then 220
150 for k=(p*p-3)/2 to 8190 step p
160 j=k/15+1 : b=m((k mod 15)+1)
170 if (f(j)/b) mod 2 then 200
180 f(j)=f(j)+b
190 c=c-1
200 next k
220 next p
230 next t
240 print c;" primes."
250 end
run
