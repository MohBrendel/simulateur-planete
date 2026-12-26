import csv
R=list(csv.DictReader(open('out/journal.csv')))
def e(r):
    d={}
    for x in r['journal'].split('|'):
        n,t,h=x.split(':');d[n]=d.get(n,0)+float(h)
    return d
L=[]
for r in R:
    d=e(r);a=float(r['alt']);la=abs(float(r['lat']));o=float(r['age_orogenese'])
    if 1200<a<4500 and 35<la<62 and 0<=o<45: L.append((min(d.get('Calcaire de plateforme',0),700)+min(d.get('Marne',0),400)+min(d.get('Flysch',0),400)+min(d.get('Grès continental',0),300),r))
L.sort(key=lambda x:-x[0]);print(len(L))
for s,r in L[:6]:print(round(s),r)
