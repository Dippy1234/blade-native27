import plistlib,sys,tempfile,unittest
from pathlib import Path
sys.path.insert(0,'tools')
import skip_setup as K
OLD=dict(name=['ann','ann@example.com'],uid=['501'],gid=['20'],home=['/Users/ann'],shell=['/bin/zsh'],realname=['Ann'],generateduid=['OLD'],passwd=['********'],
    ShadowHashData=[b'hash'],accountPolicyData=[b'x'],authentication_authority=[';ShadowHash;HASHLIST:<SALTED-SHA512-PBKDF2>',';Kerberosv5;;x',';SecureToken;'])
MARKS=dict(DidSeeCloudSetup=1,LastSeenBuddyBuildVersion='26B131',LastSeenSiriProductVersion='27.2.1',selectedFDEEscrowType='DeclinedFDE')
class Skip(unittest.TestCase):
    def tree(self,t):
        d=Path(t);n=d/K.NODE
        for f in ('users','groups'):(n/f).mkdir(parents=True)
        (d/'Users/Shared').mkdir(parents=True);(d/'Library/Preferences').mkdir(parents=True)
        (n/'groups/admin.plist').write_bytes(plistlib.dumps(dict(name=['admin'],users=['root'],groupmembers=['ROOT'])))
        (n/'users/root.plist').write_bytes(plistlib.dumps(dict(name=['root'],uid=['0'])));(n/'users/nobody.plist').write_bytes(plistlib.dumps(dict(uid=['-2'])))
        (n/'sqlindex').write_bytes(b'i');(n/'sqlindex-wal').write_bytes(b'w');return d,n
    def test_put_and_undo(self):
        with tempfile.TemporaryDirectory() as t:
            d,n=self.tree(t);before=(n/'groups/admin.plist').read_bytes();owners={}
            own=lambda p,u,g:owners.__setitem__(str(p).replace('.blade-new',''),(u,g))
            K.put(OLD,MARKS,d,'27.3.1','26C91',{'com.apple.HIToolbox.plist':{'a':1}},own)
            r=plistlib.loads((n/'users/ann.plist').read_bytes());g=plistlib.loads((n/'groups/admin.plist').read_bytes())
            self.assertEqual((r['name'],r['ShadowHashData'],r['authentication_authority']),(['ann'],[b'hash'],OLD['authentication_authority'][:1]))
            self.assertNotEqual(r['generateduid'],['OLD']);self.assertEqual(g['groupmembers'],['ROOT',*r['generateduid']]);self.assertEqual(g['users'],['root','ann'])
            s=plistlib.loads((d/'Users/ann/Library/Preferences/com.apple.SetupAssistant.plist').read_bytes())
            self.assertEqual((s['LastSeenBuddyBuildVersion'],s['LastSeenSiriProductVersion'],s['selectedFDEEscrowType']),('26C91','27.3.1','DeclinedFDE'))
            self.assertTrue((d/'private/var/db/.AppleSetupDone').exists());self.assertFalse(list(n.glob('sqlindex*')))
            self.assertEqual((n/'users/ann.plist').stat().st_mode&0o777,0o600)
            self.assertTrue(all(o==((501,20) if '/Users/ann' in p else (0,0)) for p,o in owners.items()))
            with self.assertRaises(SystemExit):K.put(OLD,MARKS,d,'27.3.1','26C91',None,own)
            K.undo(d);self.assertEqual((n/'groups/admin.plist').read_bytes(),before)
            self.assertFalse((n/'users/ann.plist').exists() or (d/'private/var/db/.AppleSetupDone').exists() or (d/'Users/ann').exists() or (d/K.KEPT).exists())
            K.put(OLD,MARKS,d,'27.3.1','26C91',None,own)
    def test_other_accounts_are_refused(self):
        for bad in (dict(OLD,uid=['502']),dict(OLD,name=['../x']),dict(OLD,authentication_authority=[])):
            with tempfile.TemporaryDirectory() as t:
                d,n=self.tree(t)
                with self.assertRaises(SystemExit):K.put(bad,MARKS,d,'27.3.1','26C91',None,lambda *a:0)
                self.assertFalse((d/K.KEPT).exists())
if __name__=='__main__':unittest.main()
