import hashlib,os,re,tempfile,unittest,uuid
from pathlib import Path
from unittest.mock import patch
import install_survey as survey
import micron_stage as stage
import micron_install as install


class Micron(unittest.TestCase):
    def test_binding(self):
        old=(stage.PAIRED/'binding.h').read_text().splitlines()
        new=stage.micron_binding().splitlines()
        changed=[(a,b) for a,b in zip(old,new) if a!=b]
        esp=','.join(map(str,uuid.UUID(stage.ESP_UUID).bytes_le))
        self.assertEqual(len(new),len(old)+1)
        self.assertIn('#define ROOT_START 2099200ULL',new)
        self.assertIn('#define ESP_SECTORS 2097152ULL',new)
        self.assertIn('static const unsigned char esp_id[]={'+esp+'};',new)
        # Volume, partition and APFS block checks are untouched.
        for key in ('ROOT_VOLUME','ROOT_PARTITION','ROOT_SECTORS','volume_id','partition_id','root_blocks'):
            self.assertEqual([l for l in old if key in l],[l for l in new if key in l])

    def test_build(self):
        returning,entry,collection,report=stage.build()
        self.assertEqual(report['returning_sha256'],survey.MICRON)
        self.assertEqual(hashlib.sha256(returning.read_bytes()).hexdigest(),survey.MICRON)
        self.assertIn(stage.ROOT_UUID.encode(),entry.read_bytes())

    def test_copy_readback(self):
        # Same code path as the device copy, on a small synthetic image.
        with tempfile.TemporaryDirectory(dir='build') as folder:
            p=Path(folder)
            image=p/'image.img'
            start,size=16,8<<20
            data=os.urandom(1<<20)+bytes(3<<20)+os.urandom(4<<20)
            with image.open('wb') as f:
                f.truncate(start*512)
                f.seek(start*512);f.write(data)
            target=p/'target.img'
            with target.open('wb') as f:f.write(os.urandom(size))   # stale contents
            expected=hashlib.sha256(data).hexdigest()
            with patch.multiple(install,SYSTEM=image,IMAGE_ROOT_START=start,ROOT_BYTES=size,CHUNK=1<<20):
                fd=os.open(target,os.O_WRONLY)
                try:self.assertEqual(install.write_root(fd,lambda n:None),expected)
                finally:os.close(fd)
                fd=os.open(target,os.O_RDONLY|os.O_DIRECT)
                try:self.assertEqual(install.read_root(fd,lambda n:None),expected)
                finally:os.close(fd)
                with target.open('r+b') as f:f.seek(5<<20);f.write(b'x')
                fd=os.open(target,os.O_RDONLY|os.O_DIRECT)
                try:self.assertNotEqual(install.read_root(fd,lambda n:None),expected)
                finally:os.close(fd)

    def test_launcher_chain(self):
        self.assertEqual(survey.PREVIOUS[survey.MICRON],(survey.ISOLATE,))
        self.assertIn(survey.MICRON,survey.PREVIOUS[survey.ISOLATE])
        self.assertEqual(survey.SYSTEM_PARTUUID,stage.ROOT_UUID)
        self.assertEqual(survey.PARTUUID.upper(),stage.ESP_UUID)


if __name__=='__main__':
    unittest.main()
