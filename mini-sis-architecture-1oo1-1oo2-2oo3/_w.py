import os
BASE = os.getcwd()
def w(r,c):
 p=os.path.join(BASE,r);os.makedirs(os.path.dirname(p),exist_ok=True);open(p,"w").write(c);print(f"OK {r} ({len(c.splitlines())}L)")
