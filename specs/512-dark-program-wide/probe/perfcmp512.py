"""Feature 512: compare paint timings of alternating probe runs (HEAD0 vs fixed build).

Usage (from this folder): python perfcmp512.py H1,H2 F1,F2 [dark|default]
H* / F* are capture labels (captures_<label>/inventory/perf.tsv) of HEAD0 and of the fixed build,
run alternately; samples <= 0.5 ms are broken captures and skipped. Prints the median ratio F/H of
the per-window means and of the best-of values, the per-pair medians, the same-build drift (H2/H1)
and the windows whose best-of is more than +10 % and > 1 ms slower.
"""
import statistics as st, sys
def load(l):
    d={}
    for line in open(f'captures_{l}/inventory/perf.tsv',encoding='utf-8'):
        p=line.rstrip('\n').split('\t')
        try: d[(p[0],p[1].lower())]=float(p[2])
        except: pass
    return d
H=sys.argv[1].split(','); F=sys.argv[2].split(',')
L={l:load(l) for l in H+F}
keys=[k for k in L[H[0]] if all(k in L[x] and L[x][k]>0.5 for x in H+F) and k[1]==(sys.argv[3] if len(sys.argv)>3 else "dark")]
hm=[st.mean([L[x][k] for x in H]) for k in keys]; fm=[st.mean([L[x][k] for x in F]) for k in keys]
hb=[min(L[x][k] for x in H) for k in keys]; fb=[min(L[x][k] for x in F) for k in keys]
print(len(keys),'median mean-ratio F/H',round(st.median([f/h for f,h in zip(fm,hm)]),3),'median best-of ratio',round(st.median([f/h for f,h in zip(fb,hb)]),3),'sum H',round(sum(hm),1),'sum F',round(sum(fm),1))
for i in range(len(H)): print(' pair',i+1,F[i],'/',H[i],round(st.median([L[F[i]][k]/L[H[i]][k] for k in keys if L[H[i]][k]>0]),3))
if len(H)>1: print(' same build', H[1],'/',H[0], round(st.median([L[H[1]][k]/L[H[0]][k] for k in keys if L[H[0]][k]>0]),3))
for k,h,f,a,b in zip(keys,hm,fm,hb,fb):
    if b>a*1.1 and b-a>1: print('  best-of over +10%:',k[0],[round(L[x][k],2) for x in H],'|',[round(L[x][k],2) for x in F])
