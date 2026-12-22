import json,os,plistlib,sys,tempfile,unittest
from pathlib import Path
from unittest import mock
sys.path.insert(0,str(Path(__file__).resolve().parent.parent/'updater'))
import engine

def row(v,b,url=None,sha='a'*40):
    return dict(ProductVersion=v,BuildVersion=b,FirmwareURL=url or f'{engine.HOST}x/U_{v}_{b}_Restore.ipsw',FirmwareSHA1=sha)
class Updater(unittest.TestCase):
    def setUp(self):
        self.dir=tempfile.TemporaryDirectory();b=Path(self.dir.name)
        for p in (mock.patch.object(engine,'BUILD',b),mock.patch.object(engine,'STATE',b/'updater'),
                  mock.patch.object(engine,'running',lambda:('27.2.1','26B131'))):p.start();self.addCleanup(p.stop)
        (b/'updater').mkdir();self.addCleanup(self.dir.cleanup)
        self.new=dict(version='27.3.1',build='26C91',url=engine.HOST+'x/U.ipsw',sha1='7110eda4d09e062aa5e4a390b0a572ac0d2c0220',size=4)
        (b/'updater/latest.json').write_text(json.dumps(self.new))
    def put(self,data):p=engine.ipsw(self.new);p.parent.mkdir(exist_ok=True);p.write_bytes(data);os.utime(p,(1,1));return p
    def test_newest_by_number_not_by_text(self):
        found=engine.newest(plistlib.dumps({'a':{'b':row('27.9','1A'),'c':{'d':row('27.10','1B')}}}))
        self.assertEqual((found['version'],found['build']),('27.10','1B'))
    def test_only_apples_server(self):
        for bad in (row('28.0','1C','http://updates.cdn-apple.com/x.ipsw'),row('28.0','1C','https://example.com/x.ipsw'),row('28.0','1C',sha='zz'),row('28.0','../x')):
            self.assertEqual(engine.newest(plistlib.dumps({'a':bad,'b':row('27.1','1A')}))['version'],'27.1')
        with self.assertRaises(engine.Stop):engine.newest(plistlib.dumps({}))
    def test_steps_in_order(self):
        self.assertEqual(engine.plan()['next'],'download')
        self.put(b'1234');self.assertEqual(engine.plan()['next'],'verify')
        engine.verify();states={s['id']:s['state'] for s in engine.plan()['steps']}
        self.assertEqual((states['verify'],states['convert'],states['install']),('done','waiting','waiting'))
    def test_wrong_or_changed_file(self):
        self.put(b'1235')
        with self.assertRaises(engine.Stop):engine.verify()
        self.assertFalse(engine.checked(self.new))
        p=self.put(b'1234');engine.verify();self.assertTrue(engine.checked(self.new))
        os.utime(p,(2,2));self.assertFalse(engine.checked(self.new))
    def test_no_update_when_newest(self):
        with mock.patch.object(engine,'running',lambda:('27.3.1','26C91')):self.assertFalse(engine.plan()['update'])
    def test_leaves_another_download_alone(self):
        p=self.put(b'12');os.utime(p)
        with mock.patch.object(engine,'latest',lambda fresh=False:self.new),self.assertRaises(engine.Stop):engine.download()
        self.assertEqual(p.read_bytes(),b'12')
if __name__=='__main__':unittest.main()
