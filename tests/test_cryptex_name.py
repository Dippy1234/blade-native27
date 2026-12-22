"""blade_translator_name (rootprobe/translator.c) as compiled code: only our folder's own name is shown differently, and only when switched on."""
import re,subprocess,tempfile,unittest
from pathlib import Path
CC=Path.home()/'xnu86-kit/gpu-build/bin/mac-clang'
class Name(unittest.TestCase):
    def test_name(self):
        text=Path('rootprobe/translator.c').read_text();f=re.search(r'^const char \*\nblade_translator_name\(.*?^}\n',text,re.S|re.M).group()
        with tempfile.TemporaryDirectory() as t:
            c=Path(t)/'n.c';c.write_text('''#include <string.h>
#include <stdbool.h>
#define os_atomic_load(p,m) (*(p))
static bool blade_tr_on;static char blade_tr_cryptexes[24];
'''+f+'''int main(void){const char*a="Cryptexes-26C91",*b="Cryptexes",*c="Cryptexes-26C910";
if(blade_translator_name(a)!=a)return 1;blade_tr_on=true;if(blade_translator_name(a)!=a||blade_translator_name("")[0]||blade_translator_name(0))return 2;
strcpy(blade_tr_cryptexes,a);if(strcmp(blade_translator_name(a),b))return 3;return blade_translator_name(b)!=b||blade_translator_name(c)!=c||blade_translator_name(0)?4:0;}''')
            subprocess.run([CC,'-Wall','-Werror',c,'-o',c.with_suffix('')],check=True);self.assertEqual(subprocess.run([c.with_suffix('')]).returncode,0)
if __name__=='__main__':unittest.main()
