import gzip, http.server, json, os, ssl, subprocess, tempfile, threading
from pathlib import Path
os.chdir(Path(__file__).resolve().parents[1])
class HA(http.server.BaseHTTPRequestHandler):
    state = "on"
    def do_GET(self):
        if self.headers.get("Authorization") != "Bearer fixture":
            self.send_error(401)
            return
        if self.path=="/api/":
            self.reply({"message":"API running."})
            return
        assert self.path == "/api/states"
        self.reply([dict(entity_id="sensor.temp",state="21",attributes={"unit_of_measurement":"°C"}),
                    dict(entity_id="light.test",state=HA.state,attributes={"friendly_name":"Salón"})])
    def do_POST(self):
        assert self.headers["Authorization"]=="Bearer fixture"
        if self.path=="/api/template":
            self.rfile.read(int(self.headers["Content-Length"]))
            self.reply([])
            return
        assert self.path=="/api/services/light/turn_"+("off" if HA.state=="on" else "on")
        assert json.loads(self.rfile.read(int(self.headers["Content-Length"])))=={"entity_id":"light.test"}
        HA.state="off" if HA.state=="on" else "on"
        self.reply([])
    def reply(self,obj):
        self.send_response(200)
        data=json.dumps(obj).encode()
        if self.path=="/api/states":
            assert "gzip" in self.headers.get("Accept-Encoding","")
            data=gzip.compress(data)
            self.send_header("Content-Encoding","gzip")
        self.send_header("Content-Length",str(len(data)))
        self.end_headers()
        self.wfile.write(data)
with tempfile.TemporaryDirectory() as d:
    cert,key=d+"/cert.pem",d+"/key.pem"
    subprocess.check_call(["openssl","req","-x509","-newkey","rsa:2048","-nodes","-days","1","-subj","/CN=localhost","-addext","subjectAltName=IP:127.0.0.1","-keyout",key,"-out",cert],stderr=subprocess.DEVNULL)
    srv=http.server.HTTPServer(("127.0.0.1",0),HA)
    ctx=ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    ctx.load_cert_chain(cert,key)
    srv.socket=ctx.wrap_socket(srv.socket,server_side=True)
    threading.Thread(target=srv.serve_forever,daemon=True).start()
    subprocess.check_call(["c++","-std=c++20","-Ivendor","-Isrc","tests/api.cpp","-lcurl","-o",d+"/test"])
    subprocess.check_call([d+"/test","https://127.0.0.1:"+str(srv.server_port),cert])
    root=Path.cwd()
    if (root/"HomeNX2-linux").exists():
        tmp=Path(d)/"romfs"
        tmp.mkdir()
        for file in ("Outfit.ttf","design.png"):
            (tmp/file).symlink_to(root/"romfs"/file)
        (tmp/"cacert.pem").symlink_to(cert)
        subprocess.check_call([root/"HomeNX2-linux","--fixture","https://127.0.0.1:"+str(srv.server_port)],cwd=d,env=dict(os.environ,SDL_VIDEODRIVER="dummy"))
        assert HA.state=="on"
    srv.shutdown()
    print("OK HTTPS, lectura, cambio de estado, token, certificado y límites de escritura")
