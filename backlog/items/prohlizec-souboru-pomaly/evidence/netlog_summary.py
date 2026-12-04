import json,sys
from collections import defaultdict
d=json.loads(open(sys.argv[1],encoding='utf-8').read())
c=d['constants']; et={v:k for k,v in c['logEventTypes'].items()}; st={v:k for k,v in c['logSourceType'].items()}; ph={v:k for k,v in c['logEventPhase'].items()}
evs=d['events']
by=defaultdict(list)
for e in evs: by[e['source']['id']].append(e)
for sid,L in sorted(by.items(), key=lambda x:int(x[1][0]['time'])):
    s=st[L[0]['source']['type']]; t0=int(L[0]['time']); t1=int(L[-1]['time'])
    if s=='URL_REQUEST':
        u=[e.get('params',{}).get('url') for e in L if e.get('params',{}).get('url')]
        print(' URL',t0, t1-t0,'ms',(u[0][:90] if u else ''))
    elif s=='HTTP_STREAM_JOB_CONTROLLER':
        u=L[0].get('params',{}).get('url','')
        if 'codeview' in u:
            pr=[ (int(e['time'])-t0, et[e['type']], ph[e['phase']][6:]) for e in L if 'PROXY' in et[e['type']]]
            print(' NAV-PRECONNECT',t0,'dur',t1-t0, pr[:4])
    elif s in ('PROXY_RESOLUTION_SERVICE','PAC_FILE_DECIDER','PROXY_CONFIG_SERVICE') or 'PAC' in s:
        print(' ',s,t0,'dur',t1-t0, [et[e['type']] for e in L][:6])
