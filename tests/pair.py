import os, ssl, json, time, subprocess, http.client, tempfile, pathlib, urllib.parse
from PIL import Image
import zxingcpp
root=pathlib.Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory() as tmp:
    path=pathlib.Path(tmp)
    (path/'romfs').symlink_to(root/'romfs')
    (path/'language.txt').write_text('en')
    proc=subprocess.Popen([root/'HomeNX2-linux','--pair-test'],cwd=tmp,env=dict(os.environ,SDL_VIDEODRIVER='dummy'))
    try:
        for i in range(120):
            time.sleep(.05)
            if proc.poll() is not None:raise Exception(proc.returncode)
            if (path/'test-qr.bmp').exists():break
        time.sleep(.15)
        image=Image.open(path/'test-qr.bmp')
        url=urllib.parse.urlsplit(zxingcpp.read_barcode(image.convert('RGB')).text)
        assert url.hostname=='127.0.0.1' and len(url.fragment)==48
        ctx=ssl.create_default_context(cadata=ssl.get_server_certificate((url.hostname,url.port)))
        def call(code=None):
            h=http.client.HTTPSConnection(url.netloc,context=ctx,timeout=5)
            if code is None:h.request('GET','/')
            else:h.request('POST','/pair',json.dumps(dict(url='https://ha.example.org',token='fixture',code=code)),{'Content-Type':'application/json','Origin':'https://'+url.netloc})
            r=h.getresponse()
            body=r.read()
            h.close()
            return r.status,body
        status,page=call()
        assert status==200 and b'Send to console' in page
        assert call('0'*48)[0]==400
        assert call(url.fragment)[0]==200
        assert proc.wait(timeout=4)==0
        print('OK QR read, HTTPS, English mobile page, invalid code rejected, valid transfer and cancel')
    finally:
        if proc.poll() is None:proc.kill()
