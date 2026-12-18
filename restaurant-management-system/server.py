#!/usr/bin/env python3
"""Restaurant POS web service. Persistent SQLite API; stdlib only."""
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
import os, json, sqlite3, hashlib, secrets, time, hmac
ROOT=Path(__file__).resolve().parent
DB=os.getenv("RMS_DB", str(ROOT/"data"/"restaurant.sqlite3"))
PORT=int(os.getenv("PORT","8080"))
ADMIN=os.getenv("RMS_ADMIN_PASSWORD")
if not ADMIN or len(ADMIN)<16:
    raise RuntimeError("Set a strong RMS_ADMIN_PASSWORD (16+ characters) in the service environment.")
def db():
    Path(DB).parent.mkdir(parents=True,exist_ok=True)
    c=sqlite3.connect(DB); c.row_factory=sqlite3.Row
    c.execute("PRAGMA journal_mode=WAL")
    c.executescript("""
    CREATE TABLE IF NOT EXISTS users(username TEXT PRIMARY KEY,salt TEXT NOT NULL,hash TEXT NOT NULL,role TEXT NOT NULL);
    CREATE TABLE IF NOT EXISTS sessions(token_hash TEXT PRIMARY KEY,username TEXT NOT NULL,expires INTEGER NOT NULL);
    CREATE TABLE IF NOT EXISTS menu(id INTEGER PRIMARY KEY AUTOINCREMENT,name TEXT NOT NULL,category TEXT NOT NULL,price INTEGER NOT NULL,available INTEGER NOT NULL DEFAULT 1);
    CREATE TABLE IF NOT EXISTS orders(id INTEGER PRIMARY KEY AUTOINCREMENT,items TEXT NOT NULL,total INTEGER NOT NULL,status TEXT NOT NULL,created INTEGER NOT NULL);
    """)
    if not c.execute("SELECT 1 FROM users WHERE username='admin'").fetchone():
        salt=secrets.token_bytes(16); digest=hashlib.pbkdf2_hmac("sha256",ADMIN.encode(),salt,260000)
        c.execute("INSERT INTO users VALUES(?,?,?,'Admin')",("admin",salt.hex(),digest.hex()))
    if c.execute("SELECT COUNT(*) FROM menu").fetchone()[0]==0:
        c.executemany("INSERT INTO menu(name,category,price,available) VALUES(?,?,?,1)",[
        ("Classic Margherita","Pizza",29900),("Farmhouse Pizza","Pizza",39900),("Paneer Tikka","Starters",24900),("Butter Chicken","Mains",34900),("Dal Makhani","Mains",26900),("Gulab Jamun","Desserts",9900)])
    c.commit(); return c
def user(h):
    token=h.headers.get("Authorization","").removeprefix("Bearer ").strip()
    if not token:return None
    c=db(); r=c.execute("SELECT username FROM sessions WHERE token_hash=? AND expires>?",(hashlib.sha256(token.encode()).hexdigest(),int(time.time()))).fetchone(); c.close()
    return r["username"] if r else None
class H(BaseHTTPRequestHandler):
    def log_message(self,*a): pass
    def send(self,status,obj,typ="application/json"):
        b=(json.dumps(obj).encode() if typ=="application/json" else obj.encode())
        self.send_response(status); self.send_header("Content-Type",typ+"; charset=utf-8"); self.send_header("Content-Length",str(len(b))); self.send_header("Cache-Control","no-store"); self.send_header("X-Content-Type-Options","nosniff"); self.end_headers(); self.wfile.write(b)
    def body(self):
        n=int(self.headers.get("Content-Length","0"))
        if n>1000000: raise ValueError("Request too large")
        return json.loads(self.rfile.read(n) or b"{}")
    def do_GET(self):
        p=self.path.split("?")[0]
        if p=="/api/health": return self.send(200,{"ok":True,"name":"Restaurant POS"})
        if p=="/" or p=="/index.html":
            return self.send(200,(ROOT/"index.html").read_text(), "text/html")
        if not user(self): return self.send(401,{"error":"Sign in required"})
        c=db()
        if p=="/api/menu": out=[dict(x) for x in c.execute("SELECT * FROM menu ORDER BY category,name")]
        elif p=="/api/orders": out=[dict(x) for x in c.execute("SELECT * FROM orders ORDER BY id DESC LIMIT 100")]
        elif p=="/api/summary":
            out={"todayOrders":c.execute("SELECT COUNT(*) FROM orders WHERE date(created,'unixepoch')=date('now')").fetchone()[0],"revenue":c.execute("SELECT COALESCE(SUM(total),0) FROM orders WHERE status='PAID'").fetchone()[0],"openOrders":c.execute("SELECT COUNT(*) FROM orders WHERE status='OPEN'").fetchone()[0]}
        else: c.close(); return self.send(404,{"error":"Not found"})
        c.close(); return self.send(200,out)
    def do_POST(self):
        p=self.path.split("?")[0]
        try: d=self.body()
        except Exception as e:return self.send(400,{"error":str(e)})
        if p=="/api/login":
            if d.get("username")!="admin": return self.send(401,{"error":"Invalid credentials"})
            c=db(); r=c.execute("SELECT salt,hash FROM users WHERE username='admin'").fetchone()
            test=hashlib.pbkdf2_hmac("sha256",str(d.get("password","")).encode(),bytes.fromhex(r["salt"]),260000).hex()
            if not hmac.compare_digest(test,r["hash"]): c.close(); return self.send(401,{"error":"Invalid credentials"})
            token=secrets.token_urlsafe(36); c.execute("INSERT INTO sessions VALUES(?,?,?)",(hashlib.sha256(token.encode()).hexdigest(),"admin",int(time.time())+43200)); c.commit(); c.close()
            return self.send(200,{"token":token,"username":"admin"})
        if not user(self): return self.send(401,{"error":"Sign in required"})
        c=db()
        if p=="/api/menu":
            name=str(d.get("name","")).strip(); category=str(d.get("category","General")).strip(); price=int(d.get("price",0))
            if not name or price<1 or price>100000000: c.close(); return self.send(400,{"error":"Enter a valid item and price"})
            c.execute("INSERT INTO menu(name,category,price) VALUES(?,?,?)",(name,category,price))
        elif p=="/api/orders":
            items=d.get("items",[])
            if not isinstance(items,list) or not items: c.close(); return self.send(400,{"error":"Add at least one item"})
            total=0; clean=[]
            for it in items:
                row=c.execute("SELECT id,name,price,available FROM menu WHERE id=?",(int(it.get("id",0)),)).fetchone()
                qty=int(it.get("qty",0))
                if not row or not row["available"] or qty<1 or qty>99: c.close(); return self.send(400,{"error":"Invalid or unavailable item"})
                total+=row["price"]*qty; clean.append({"id":row["id"],"name":row["name"],"price":row["price"],"qty":qty})
            c.execute("INSERT INTO orders(items,total,status,created) VALUES(?,?,'OPEN',?)",(json.dumps(clean),total,int(time.time())))
        else: c.close(); return self.send(404,{"error":"Not found"})
        c.commit(); c.close(); return self.send(201,{"ok":True})
    def do_PATCH(self):
        if not user(self): return self.send(401,{"error":"Sign in required"})
        try:d=self.body()
        except Exception as e:return self.send(400,{"error":str(e)})
        c=db(); oid=int(d.get("id",0)); status=d.get("status")
        if status not in ("OPEN","PREPARING","READY","PAID","CANCELLED"): c.close(); return self.send(400,{"error":"Invalid status"})
        cur=c.execute("UPDATE orders SET status=? WHERE id=?",(status,oid)); c.commit(); c.close()
        return self.send(200,{"ok":True}) if cur.rowcount else self.send(404,{"error":"Order not found"})
if __name__=="__main__":
    db().close()
    print("Restaurant POS listening on",PORT)
    ThreadingHTTPServer(("0.0.0.0",PORT),H).serve_forever()
