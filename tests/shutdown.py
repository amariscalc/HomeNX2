"""Desktop tests. The final hand-off to hbloader requires actual hardware."""
import tempfile, pathlib, os, subprocess, ssl, threading, time, http.server
root=pathlib.Path(__file__).resolve().parents[1]
class Stall(http.server.BaseHTTPRequestHandler):
    def do_GET(self):
        started.set()
        done.wait(8)
with tempfile.TemporaryDirectory() as d:
    p=pathlib.Path(d)
    subprocess.run(['c++','-std=c++20','-Isrc','tests/shutdown.cpp','-o',p/'gate'],cwd=root,check=True)
    subprocess.run([p/'gate'],check=True)
    (p/'romfs').mkdir()
    for name in ['design.png','Outfit.ttf']:
        (p/'romfs'/name).symlink_to(root/'romfs'/name)
    def run(reason,*args):
        env=dict(os.environ,SDL_VIDEODRIVER='dummy',HOMENX2_TEST_LOG='1')
        subprocess.run([root/'HomeNX2-linux',*args],cwd=d,env=env,check=True,timeout=6)
        log=(p/'exit.log').read_text().splitlines()
        assert log[1]==reason and log[-1]=='return main',log
        assert log.index('worker stopped')<log.index('SDL closed')<log.index('curl closed')
        print('OK',args[0],args[1] if args[0]=='--exit-test' else 'active transfer')
    for mode in ('home','demo','pair','back'):
        run('back' if mode=='back' else 'plus','--exit-test',mode)
    started,done=threading.Event(),threading.Event()
    cert,key=p/'romfs'/'cacert.pem',p/'key.pem'
    subprocess.run(['openssl','req','-x509','-newkey','rsa:2048','-nodes','-days','1','-subj','/CN=localhost','-addext','subjectAltName=IP:127.0.0.1','-keyout',key,'-out',cert],check=True,stderr=subprocess.DEVNULL)
    srv=http.server.HTTPServer(('127.0.0.1',0),Stall)
    ctx=ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    ctx.load_cert_chain(cert,key)
    srv.socket=ctx.wrap_socket(srv.socket,server_side=True)
    threading.Thread(target=srv.serve_forever,daemon=True).start()
    try:
        run('plus','--exit-transfer','https://127.0.0.1:'+str(srv.server_port))
        assert started.is_set()
        assert 'waiting for worker' in (p/'exit.log').read_text()
    finally:
        done.set()
        srv.shutdown()
        srv.server_close()
