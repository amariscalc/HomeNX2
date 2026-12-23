"""Real WSS handshake against an isolated mock; skip where curl has no WSS."""
import asyncio, json, ssl, subprocess, sys, tempfile
from pathlib import Path
from websockets.asyncio.server import serve
async def test(exe):
    with tempfile.TemporaryDirectory() as d:
        cert,key=Path(d)/"cert.pem",Path(d)/"key.pem"
        subprocess.run(["openssl","req","-x509","-newkey","rsa:2048","-nodes","-days","1","-subj","/CN=localhost","-addext","subjectAltName=IP:127.0.0.1","-keyout",key,"-out",cert],check=True,stderr=subprocess.DEVNULL)
        ctx=ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER);ctx.load_cert_chain(cert,key)
        async def handler(ws):
            assert ws.request.path=="/api/websocket"
            await ws.send(json.dumps({"type":"auth_required"}))
            assert json.loads(await ws.recv())=={"type":"auth","access_token":"fixture"}
            await ws.send(json.dumps({"type":"auth_ok"}))
            assert json.loads(await ws.recv())=={"id":1,"type":"subscribe_events","event_type":"state_changed"}
            await ws.send(json.dumps({"id":1,"type":"result","success":True}))
            await ws.send(json.dumps({"id":1,"type":"event","event":{"event_type":"state_changed"}}))
            q=json.loads(await ws.recv())
            assert q["type"]=="persistent_notification/get"
            await ws.send(json.dumps({"id":q["id"],"type":"result","success":True,"result":[{"notification_id":"backup","title":"Backup complete","message":"Backup finished.","created_at":"2026-12-23T12:00:00Z"}]}))
            q=json.loads(await ws.recv())
            assert q["type"]=="persistent_notification/get"
            await ws.send(json.dumps({"id":q["id"],"type":"result","success":True,"result":[]}))
            await ws.wait_closed()
        async with serve(handler,"127.0.0.1",0,ssl=ctx) as srv:
            port=srv.sockets[0].getsockname()[1]
            proc=await asyncio.create_subprocess_exec(exe,f"https://127.0.0.1:{port}",str(cert))
            code=await asyncio.wait_for(proc.wait(),15)
            if code==77: print("SKIP curl lacks WebSocket; REST fallback")
            else:
                assert code==0,code
                print("OK authenticated TLS WebSocket event and notification refresh")
asyncio.run(test(sys.argv[1]))
