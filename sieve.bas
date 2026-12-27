10 rem byte sieve in blocks of 512 odds
12 rem j marks the odd number 2*(b+j)+1
14 rem m(i) tracks the next multiple
20 dim f(512),m(63)
30 for t=1 to 10
40 c=0
50 for i=1 to 63
60 p=i+i+1 : m(i)=(p*p-1)/2
70 next i
80 for b=0 to 7680 step 512
90 n=512 : if b=7680 then n=511
100 for j=1 to n
110 f(j)=1
120 next j
130 for i=1 to 63
140 k=m(i)-b : if k>n then 190
150 p=i+i+1
160 f(k)=0 : k=k+p
170 if k<=n then 160
180 m(i)=k+b
190 next i
200 for j=1 to n
210 c=c+f(j)
220 next j
230 next b
240 next t
250 print c;" primes."
260 end
run
