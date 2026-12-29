from pathlib import Path
import subprocess,sys,tempfile
from datetime import datetime,timedelta
here=Path(__file__).resolve().parent
sys.path.insert(0,str(here.parents[1]/'OBD1and2'))
from g2500_aldl.logs import read_winaldl_log,validate_winaldl_log
from g2500_aldl.history import newest_history
from g2500_aldl.decoder import DecoderConfig
with tempfile.TemporaryDirectory(dir=here) as tmp:
    d=Path(tmp)
    def boot(mode):
        subprocess.run([str(here/'logcheck.exe'),str(mode),*[p.name for p in d.glob('*_LOG.txt')]],cwd=d,check=True)
    boot(0)
    files=sorted(d.glob('*_LOG.txt'))
    assert len(files)==2
    for name,p in zip(('a058','a179'),files):
        rows=list(read_winaldl_log(p))
        assert len(rows)==256 and all(r.snapshot.data_standard==name for r in rows)
        for k,row in enumerate(rows):
            assert row.snapshot.raw==bytes((k+31*i)&255 for i in range(len(row.snapshot.raw)))
        result=validate_winaldl_log(p)
        print(name,result.rows,result.comparisons['us'],result.mismatch_counts['us'],result.examples['us'][:2])
        assert 'us' in result.compatible_units
        assert newest_history(d,DecoderConfig(data_standard=name)).path==p
    def stamp(p,index):
        return datetime.strptime(p.name,'%Y%m%d_%H%M%S_LOG.txt')+timedelta(seconds=list(read_winaldl_log(p))[index].time_seconds)
    assert stamp(files[0],0)==datetime(1970,1,1)
    last=stamp(files[-1],-1)
    with files[-1].open('ab') as f:f.write(b'970.9\t123\t5')
    for i in range(3):
        boot(1)
        p=sorted(d.glob('*_LOG.txt'))[-1]
        first=stamp(p,0)
        print('restart',last,first)
        assert first-last==timedelta(days=1)
        last=stamp(p,-1)
    print('PASS recovery, profile switch, zero origin and 24-hour offsets')


    # Recovery from genuine logger output with stable PROM and a damaged tail.
    for length,src in zip((20,23),files):
        header,*rows=src.read_bytes().splitlines()
        out=[]
        for j,row in enumerate(rows[:5]):
            fields=row.split(b'\t')
            fields[2:4]=[b'18',b'52']
            fields[8]=str(40+j).encode()
            out.append(b'\t'.join(fields))
        broken=out[-1].split(b'\t')
        broken[8]=b'999'
        test=d/f'197102{length:02d}_000000_LOG.txt'
        test.write_bytes(b'\r\n'.join([header,*out,b'\t'.join(broken),b'9.0\t120']))
        (d/'19730101_000000_LOG.txt').write_bytes(header+b'\r\n')
        boot(length)
