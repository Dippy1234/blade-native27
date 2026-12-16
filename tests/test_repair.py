import io, os, tempfile, unittest
from pathlib import Path
from unittest.mock import patch,Mock
from gi.repository import Gio,GLib
import install_survey as app

class Repair(unittest.TestCase):
    def test_length(self):
        with tempfile.TemporaryDirectory() as d:
            for length in (2,4):
                with self.assertRaises(RuntimeError):
                    app.save_image(io.BytesIO(b'123'),Path(d)/str(length),length)

    def scenario(self,approve,swap=False):
        with tempfile.TemporaryDirectory() as d:
            root=Path(d)
            node=root/'sdx1'
            node.write_bytes(b'fake')
            bus=Mock()
            fds=Gio.UnixFDList.new()
            with node.open('rb') as f:fds.append(f.fileno())
            bus.call_with_unix_fd_list_sync.return_value=(GLib.Variant('(h)',(0,)),fds)
            calls=[]
            def operation(*args):
                calls.append(args[3])
                return GLib.Variant('(b)',(len(calls)>1,))
            bus.call_sync.side_effect=operation
            identity=Mock(return_value=(node,0,'1'))
            def dialog(message,ask=False,button=''):
                if button=='Repair BLADEEFI':
                    if swap:identity.return_value=(node,0,'2')
                    return approve
                return True
            with patch.multiple(app,PROJECT=root,SIZE=4,fingerprint=identity,identify=lambda:(node,None)), \
                 patch.object(Gio,'bus_get_sync',return_value=bus), \
                 patch.object(app.subprocess,'run',return_value=Mock(stdout=b'error',returncode=1)):
                if swap:
                    with self.assertRaisesRegex(RuntimeError,'changed'):app.repair(node,None,dialog)
                else:app.repair(node,None,dialog)
            self.assertEqual(next(root.rglob('*.img')).read_bytes(),b'fake')
            return calls
    def test_cancel(self):
        self.assertEqual(self.scenario(False),['Check'])
    def test_swap(self):
        self.assertEqual(self.scenario(True,True),['Check'])
    def test_verify(self):
        self.assertEqual(self.scenario(True),['Check','Repair','Check'])
