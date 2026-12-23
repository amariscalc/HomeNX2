"""Verify actual embedded icon and NACP. Run after make from the project root."""
from pathlib import Path
import struct,sys
def inspect_nacp(b):
    def field(offset,size):
        return b[offset:offset+size].split(b'\0')[0].decode()
    assert len(b)==0x4000
    assert field(0,512)=='HomeNX2'
    assert field(512,256)=='Alberto Antonio Mariscal Casado'
    assert field(0x3060,16)=='0.4.0'
    print('OK',field(0,512),field(512,256),field(0x3060,16))
if __name__=='__main__':
    data=Path(sys.argv[1]).read_bytes()
    if sys.argv[1].endswith('.nacp'):
        inspect_nacp(data)
    else:
        assert data[16:20]==b'NRO0'
        pos=struct.unpack_from('<I',data,24)[0]
        magic,version,i,n,a,s=struct.unpack_from('<4sIQQQQ',data,pos)
        assert magic==b'ASET' and n>0
        assert data[pos+i:pos+i+n]==Path('icon.jpg').read_bytes()
        inspect_nacp(data[pos+a:pos+a+s])
        print('OK icon.jpg',n,'bytes')
