"""bytes.py: compare the four built images with the disc files word by word; run after every landed match, since `make`
only says that a checksum differs. Prints the size difference, the number of different words and the first of them.
bytes.py: порівняти чотири зібрані файли з диском слово за словом; запускати після кожного вставленого збігу, бо `make`
каже лише, що контрольна сума інша. Друкує різницю розмірів, кількість різних слів і перші з них."""
import sys
bad = 0
for n in ('SLUS_010.53', 'RASHCDF.BIN', 'RASHCDG.BIN', 'RASHCDI.BIN'):
    try:
        a, b = (open(d + n, 'rb').read() for d in ('build/', 'disc/'))
    except FileNotFoundError as e:
        print(n, 'missing:', e.filename); bad = 1; continue
    d = [i for i in range(0, min(len(a), len(b)), 4) if a[i:i + 4] != b[i:i + 4]]
    print(n, 'size', len(a) - len(b), 'words', len(d)); bad |= a != b
    for i in d[:10]: print('  file offset 0x%X: built %s, disc %s' % (i, a[i:i + 4][::-1].hex(), b[i:i + 4][::-1].hex()))
sys.exit(bad)
