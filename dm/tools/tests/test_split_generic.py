"""shader_split: the generic program finder (generic_programs). NVN and NVN2 programs found by their own structure, in plain bytes and in zstd, zlib, gzip and LZ4 streams;
a file whose reader stopped read by the finder instead; a file no reader takes; Retro Studios' SNVN and NVN2 chunks of zstd records (Metroid Prime 4: Beyond's MaterialArchive.arc);
the game's NVN generation; the bounds. Synthetic programs only, no game files needed."""
import contextlib
import gzip
import io
import os
import random
import struct
import subprocess
import sys
import tempfile
import unittest
import zlib
from pathlib import Path
from unittest import mock

REPO = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(REPO / 'dm/tools'))
sys.path.insert(0, str(REPO / 'dm/gfx/tools'))
_had = os.environ.get('DM_GAME'); os.environ['DM_GAME'] = '010012101468C000'   # shader_split loads a profile at import; other tests expect no default game
import shader_split as ss
if _had is None: del os.environ['DM_GAME']
else: os.environ['DM_GAME'] = _had
zstd = ss.zstd_mod()

SPH1 = {'vs': 1 | 3 << 5 | 1 << 10, 'ps': 2 | 3 << 5 | 5 << 10}   # NVN SPH word 0: type, version 3, shader type
SPH2 = {'vs': 1 | 4 << 5 | 1 << 10, 'ps': 2 | 4 << 5 | 5 << 10}   # NVN2's, version 4 (Metroid Prime 4: Beyond's)


def nvn1(st, tag, n=0x100, own=0x880, extra=0):
    """An NVN program stage: (control section, code area). extra: bytes GLSLC puts after the section (+0x7e8 / +0x7ec)"""
    ctl = bytearray(own + extra); ctl[:4] = ss.CTL_MAGIC; struct.pack_into('<I', ctl, 4, 1); struct.pack_into('<I', ctl, 0x20, own); struct.pack_into('<I', ctl, 0x704, n)
    if extra: struct.pack_into('<II', ctl, 0x7e8, own, extra)
    code = bytearray(n)
    if st == 'cs': code[:4] = ss.CS_MAGIC; struct.pack_into('<3I', ctl, 0x748, 64, 1, 1)
    else: code[:4] = ss.GFX_MAGIC; struct.pack_into('<I', code, 0x30, SPH1[st])
    code[-4:] = struct.pack('<I', tag); ctl[0x7c0:0x7c4] = struct.pack('<I', tag)
    return bytes(ctl), bytes(code)


def nvn2(st, tag, n=0x200, own=0xd8):
    """An NVN2 program stage: a control section (version 0xc9, its length at +0x30, the code area's at +0x44, the stage byte at +0x56) and a code area (an SPH, no header)"""
    ctl = bytearray(own); ctl[:4] = ss.CTL_MAGIC; struct.pack_into('<I', ctl, 4, 0xc9); struct.pack_into('<I', ctl, 0x30, own); struct.pack_into('<I', ctl, 0x44, n)
    ctl[0x56] = {'vs': 0, 'ps': 1, 'cs': 5}[st]
    code = bytearray(n)
    if st == 'cs': struct.pack_into('<3I', ctl, 0x58, 32, 1, 1); code[:4] = b'\xc3\x79\x04\x00'
    else: struct.pack_into('<I', code, 0, SPH2[st])
    code[-4:] = struct.pack('<I', tag); ctl[0x40:0x44] = struct.pack('<I', tag)
    return bytes(ctl), bytes(code)


def record(stages, align=1):
    """A record: the code areas back to back, then the control sections back to back (each starting at the next multiple of align)"""
    out = b''.join(code for _, code in stages)
    for ctl, _ in stages: out += bytes(-len(out) % align) + ctl
    return out


def keys(stages): return {ss.skey(ctl, code) for ctl, code in stages}


def junk(n, seed=1): return random.Random(seed).randbytes(n)


def found_keys(progs): return {ss.skey(c, k) for _, _, c, k in progs}


class Streams(unittest.TestCase):
    def test_nvn2_record_in_zstd_frames(self):
        # Metroid Prime 4: Beyond's records: a zstd frame with the record, then an empty frame
        prog = [nvn2('vs', 1), nvn2('ps', 2)]
        d = junk(300) + zstd.compress(record(prog)) + zstd.compress(b'') + junk(300, 2)
        progs, short = ss.generic_programs(d, '/a.arc')
        self.assertIsNone(short)
        self.assertEqual(found_keys(progs), keys(prog))
        self.assertEqual({st for _, st, _, _ in progs}, {'vs', 'ps'})
        self.assertTrue(all(w.endswith('#var') and '#FOUND@' in w for w, *_ in progs))
        self.assertEqual(ss.var_pairs(progs), {tuple(ss.skey(*s) for s in prog)})

    def test_nvn1_record_in_zlib_and_gzip_with_aligned_sections(self):
        # a control section with data after it (0x88c bytes) and the next one at the following 16 bytes, as Metroid Prime 4's SNVN records
        prog = [nvn1('vs', 3, extra=0xc), nvn1('ps', 4)]
        for wrap in (zlib.compress, gzip.compress):
            with self.subTest(wrap.__module__):
                progs, short = ss.generic_programs(junk(64) + wrap(record(prog, 16)) + junk(64), '/b.bin')
                self.assertIsNone(short); self.assertEqual(found_keys(progs), keys(prog))

    def test_lone_compute_record_is_a_whole_stream(self):
        # a compute program's code has no header or SPH to check: taken when the record is the whole decoded stream
        for prog in ([nvn2('cs', 5)], [nvn1('cs', 6)]):
            with self.subTest(gen=ss.nvn2_ctl(prog[0][0])):
                progs, short = ss.generic_programs(zstd.compress(record(prog)), '/c.bin')
                self.assertIsNone(short); self.assertEqual([(st, ss.skey(c, k)) for _, st, c, k in progs], [('cs', ss.skey(*prog[0]))])

    @unittest.skipUnless(__import__('importlib').util.find_spec('lz4'), 'no lz4 module')
    def test_lz4_frame(self):
        import lz4.frame
        prog = [nvn2('vs', 7), nvn2('ps', 8)]
        progs, short = ss.generic_programs(junk(50) + lz4.frame.compress(record(prog)) + junk(50), '/d.bin')
        self.assertIsNone(short); self.assertEqual(found_keys(progs), keys(prog))

    def test_stream_in_a_stream(self):
        prog = [nvn2('vs', 9), nvn2('ps', 10)]
        progs, short = ss.generic_programs(zlib.compress(junk(100) + zstd.compress(record(prog))), '/e.bin')
        self.assertIsNone(short); self.assertEqual(found_keys(progs), keys(prog))

    def test_chance_matches_find_nothing(self):
        d = junk(1 << 20, 3) + b'\x78\x9c' * 64 + b'\x28\xb5\x2f\xfd' * 4
        self.assertEqual(ss.generic_programs(d, '/f.bin'), ([], None))

    def test_damaged_stream_is_not_finished(self):
        # a gzip whose check value is wrong after its programs decode: not a chance match, so the part counts as not finished
        g = bytearray(gzip.compress(record([nvn2('vs', 60), nvn2('ps', 61)]))); g[-8] ^= 1
        self.assertIn('shows programs and stops decoding', ss.generic_programs(junk(40) + g, '/q.bin')[1])

    @unittest.skipUnless(__import__('importlib').util.find_spec('lz4'), 'no lz4 module')
    def test_lz4_frame_length_takes_its_checksum(self):
        import lz4.frame
        f = lz4.frame.compress(record([nvn2('vs', 62), nvn2('ps', 63)]), content_checksum=True)
        self.assertEqual(ss.gen_decode(memoryview(f + b'tail'), 1 << 20)[1], len(f))

    def test_streams_without_a_sign_are_not_decoded_whole(self):
        with mock.patch.object(ss, 'gen_buffer', wraps=ss.gen_buffer) as buf:
            self.assertEqual(ss.generic_programs(zstd.compress(bytes(1 << 20)), '/g.bin'), ([], None))
        self.assertEqual(buf.call_count, 1)   # the file itself only: the stream of zeros showed no sign of programs


class Bounds(unittest.TestCase):
    def test_budget(self):
        d = zstd.compress(ss.CTL_MAGIC + bytes(8 << 20))   # a sign at its start, then 8 MiB of zeros from a few hundred bytes
        with mock.patch.object(ss, 'GEN_FLOOR', 1 << 20), mock.patch.object(ss, 'GEN_SPACE', 1):
            progs, short = ss.generic_programs(d, '/h.bin')
        self.assertEqual(progs, []); self.assertIn('decode to more than 1 times the file', short)

    def test_largest_stream(self):
        with mock.patch.object(ss, 'GEN_STREAM', 1 << 20):
            _, short = ss.generic_programs(zstd.compress(ss.CTL_MAGIC + bytes(2 << 20)), '/i.bin')
        self.assertIn('decodes to more than 1 MiB', short)

    def test_streams_over_the_cap_spend_the_budget(self):
        # each stream larger than GEN_STREAM is charged what it decoded: the file's budget ends the scan, not one full decode per stream
        d = b''.join(zstd.compress(ss.CTL_MAGIC + bytes(5000)) for _ in range(5))
        with mock.patch.object(ss, 'GEN_SNIFF', 64), mock.patch.object(ss, 'GEN_STREAM', 4096), mock.patch.object(ss, 'GEN_SPACE', 0), \
             mock.patch.object(ss, 'GEN_FLOOR', 10000), mock.patch.object(ss, 'gen_decode', wraps=ss.gen_decode) as dec:
            progs, short = ss.generic_programs(d, '/r.bin')
        self.assertEqual(progs, []); self.assertIn('decode to more than 0 times the file', short)
        self.assertEqual(sum(c.args[1] > 64 for c in dec.call_args_list), 3)

    def test_frame_with_a_dictionary_this_split_lacks(self):
        d = junk(40) + ss.ZSTD_MAGIC + bytes([0x01, 0x58, 7]) + junk(200, 8)   # a frame header: a 1-byte dictionary ID (7) after the window descriptor
        with mock.patch.object(ss, 'ZDICTS', {}):
            self.assertIn('naming dictionary 7', ss.generic_programs(d, '/z.bin')[1])

    def test_chance_frame_naming_a_dictionary_is_not_a_stream(self):
        # zstd's magic by chance in compressed bytes (Metroid Prime 4's 3.85 GB DuplicateData.pak): its "first block" has the reserved type 3, so no frame is there
        d = junk(40) + ss.ZSTD_MAGIC + bytes([0x01, 0x58, 7]) + bytes([0x06, 0, 0]) + junk(200, 8)
        with mock.patch.object(ss, 'ZDICTS', {}):
            self.assertEqual(ss.generic_programs(d, '/z.bin'), ([], None))

    def test_nesting(self):
        prog = [nvn2('vs', 11), nvn2('ps', 12)]
        d = record(prog)
        for _ in range(ss.GEN_NEST + 1): d = zstd.compress(d)
        progs, short = ss.generic_programs(d, '/j.bin')
        self.assertEqual(progs, []); self.assertIn('nested more than', short)


class Loose(unittest.TestCase):
    def test_sections_before_their_code(self):
        # control section, code area, control section, code area of equal lengths: each control section takes the code after it, not its neighbour's before it
        a, b = nvn1('vs', 13), nvn1('ps', 14)
        progs, short = ss.generic_programs(junk(32) + a[0] + a[1] + b[0] + b[1], '/k.bin')
        self.assertIsNone(short); self.assertEqual(found_keys(progs), keys([a, b]))

    def test_sections_after_their_code(self):
        a, b = nvn1('vs', 15), nvn1('ps', 16)
        progs, short = ss.generic_programs(junk(32) + a[1] + a[0] + junk(48, 4) + b[1] + b[0], '/l.bin')
        self.assertIsNone(short); self.assertEqual(found_keys(progs), keys([a, b]))
        self.assertTrue(all('#var' not in w for w, *_ in progs))   # lone stages: single-stage programs (separable_pairs)

    def test_nvn2_sph_must_match_the_stage_byte(self):
        ctl, code = nvn2('vs', 17)
        wrong = struct.pack('<I', SPH2['ps']) + code[4:]
        self.assertEqual(ss.generic_programs(junk(32) + ctl + wrong, '/m.bin')[0], [])

    def test_nvn2_sph_must_match_on_a_records_exact_layout(self):
        ctl, code = nvn2('vs', 64)
        progs, short = ss.generic_programs(zstd.compress(record([(ctl, struct.pack('<I', SPH2['ps']) + code[4:])])), '/s.bin')
        self.assertEqual(progs, []); self.assertIn('1 control section(s) with no code area', short)

    def test_a_tie_leaves_the_sections_both_sides_pair(self):
        # code, control, code, control, code of equal lengths: each control section's code area could be before or after it, so neither is taken
        a, b, c = nvn1('vs', 65), nvn1('ps', 66), nvn1('vs', 67)
        progs, short = ss.generic_programs(junk(32) + a[1] + a[0] + b[1] + b[0] + c[1], '/t.bin')
        self.assertEqual(progs, []); self.assertIn('2 control section(s) with no code area', short)

    def test_section_without_code_is_counted(self):
        ctl, _ = nvn1('vs', 18)
        progs, short = ss.generic_programs(junk(32) + ctl + junk(32, 5), '/n.bin')
        self.assertEqual(progs, []); self.assertIn('1 control section(s) with no code area', short)

    def test_sections_a_reader_took_are_left(self):
        a = nvn1('vs', 19)
        self.assertEqual(ss.generic_programs(a[0] + a[1], '/o.bin', readers=False, known={ss.key_ctl(a[0])}), ([], None))


class Generation(unittest.TestCase):
    def test_the_games_generation_only(self):
        one, two = [nvn1('vs', 20), nvn1('ps', 21)], [nvn2('vs', 22), nvn2('ps', 23)]
        d = zstd.compress(record(one, 16)) + zstd.compress(record(two))
        for gen, want in (('1', one), ('2', two), ('', one + two)):
            with self.subTest(gen=gen), mock.patch.dict(os.environ, {'DM_SPLIT_NVN': gen}), contextlib.redirect_stdout(io.StringIO()):
                self.assertEqual(found_keys(ss.generic_programs(d, '/p.arc')[0]), keys(want))

    def test_the_other_generations_sections_are_not_lost(self):
        two = [nvn2('vs', 68), nvn2('ps', 69)]
        d = junk(32) + nvn1('vs', 70)[0] + junk(32, 9) + zstd.compress(record(two))
        with mock.patch.dict(os.environ, {'DM_SPLIT_NVN': '2'}):
            self.assertEqual((found_keys(ss.generic_programs(d, '/u.arc')[0]), ss.generic_programs(d, '/u.arc')[1]), (keys(two), None))


class Adding(unittest.TestCase):
    def test_each_variation_keeps_its_pairs(self):
        a, b, c = nvn2('vs', 71), nvn2('ps', 72), nvn2('ps', 73)
        progs, _ = ss.generic_programs(zstd.compress(record([a, b])) + zstd.compress(record([a, c])), '/v.bin')
        pair = lambda x, y: (ss.skey(*x), ss.skey(*y))
        self.assertEqual(ss.var_pairs(ss.gen_add(ss.Shaders(), progs)), {pair(a, b), pair(a, c)})

    def test_a_copy_with_other_bytes_is_left_out(self):
        ctl, code = nvn1('vs', 74, own=0x900)   # the key takes 0x880 bytes of the section, the comparison all 0x900 (shader_sig)
        with contextlib.redirect_stdout(io.StringIO()) as out:
            found = ss.gen_add(ss.Shaders(), [('/w#FOUND@0x0', 'vs', ctl, code), ('/w#FOUND@0x1000', 'vs', ctl[:0x8ff] + b'\1', code)])
        self.assertEqual(list(found.uniq), [ss.skey(ctl, code)]); self.assertIn('this copy is left out', out.getvalue())

    def test_programs_that_would_stop_the_split_are_left_out(self):
        ctl, _ = nvn2('cs', 75, n=1); ctl = bytearray(ctl); ctl[0x56] = 7   # a mesh program of one code byte: mesh_facts reads its SPH
        with contextlib.redirect_stdout(io.StringIO()):
            progs, short = ss.generic_programs(zstd.compress(b'\1' + ctl), '/x.bin')
        self.assertEqual(progs, []); self.assertIn('shorter than its program header', short)

    def test_resume_tells_the_finders_results_apart(self):
        out = set()
        for generic, gen in ((False, ''), (True, '1'), (True, '2')):
            with mock.patch.object(ss, 'GENERIC', generic), mock.patch.dict(os.environ, {'DM_SPLIT_NVN': gen}): out.add(ss.scan_digest([], [], []))
        self.assertEqual(len(out), 3)


class PixelInputs(unittest.TestCase):
    def test_input_map_of_each_generation(self):
        # the SPH input map (words 6–13, a byte per attribute): after NVN's 0x30-byte code header, at the start of NVN2's headerless code (the cover of single-stage programs)
        for code, at in ((nvn1('ps', 76)[1], 0x48), (nvn2('ps', 77)[1], 0x18)):
            code = bytearray(code); code[at + 2] = code[at + 5] = 1   # attributes 2 and 5
            with self.subTest(at=hex(at)): self.assertEqual(ss.ps_inputs(bytes(code)), {2, 5})


def rfrm(kind, chunks):
    """A little-endian RFRM form: header, then chunks (fourcc, u64 length, three u32: a version and two zeros, data from +0x18)"""
    body = b''.join(cc + struct.pack('<QIII', len(data), 1, 0, 0) + data for cc, data in chunks)
    return b'RFRM' + struct.pack('<Q', len(body)) + bytes(8) + kind + struct.pack('<II', 22, 22) + body


def snvn_chunk(progs):
    """An SNVN / NVN2 chunk of zstd records: a small table, then each record's lengths (u32 code, u32 control, a byte, u32 stream) and its frames"""
    out = struct.pack('<4I', 1, 0, len(progs), 4)
    for prog in progs:
        rec = record(prog, 16); frames = zstd.compress(rec) + zstd.compress(b'')
        out += struct.pack('<IIBI', sum(len(k) for _, k in prog), len(rec) - sum(len(k) for _, k in prog), 0, len(frames)) + frames
    return out


class Retro(unittest.TestCase):
    ONE, TWO = [nvn1('vs', 30), nvn1('ps', 31)], [nvn2('vs', 32), nvn2('ps', 33)]
    FORM = rfrm(b'MTRL', [(b'SDX ', zstd.compress(b'DXBC' + bytes(60))), (b'NVN2', snvn_chunk([TWO])), (b'SNVN', snvn_chunk([ONE]))])

    def test_material_archive_of_zstd_records(self):
        with mock.patch.object(ss, 'GENERIC', True), mock.patch.dict(os.environ, {'DM_SPLIT_NVN': ''}):
            self.assertEqual(found_keys(ss.rfrm_shaders(self.FORM, '/MaterialArchive.arc')), keys(self.ONE + self.TWO))

    def test_curated_profile_reads_as_before(self):
        with mock.patch.object(ss, 'GENERIC', False): self.assertEqual(ss.rfrm_shaders(self.FORM, '/MaterialArchive.arc'), [])

    def test_pak_material_in_a_zstd_frame(self):
        # Metroid Prime 4: Beyond's .pak MTRL resources: the 0x20-byte header, then one zstd frame of an EXPT chunk and the MTRL form. Read as it was stored, the
        # frame's literal 'SNVN' was taken for a chunk and its last bytes for a cut stream
        expt = b'EXPT' + struct.pack('<QIII', 0x40, 1, 0, 0) + junk(0x40, 5)
        res = b'RFRM' + bytes(16) + b'MTRL' + struct.pack('<II', 219, 219) + zstd.compress(expt + self.FORM)
        with mock.patch.object(ss, 'GENERIC', True), mock.patch.dict(os.environ, {'DM_SPLIT_NVN': ''}):
            self.assertEqual(found_keys(ss.rfrm_shaders(mtrl_pak(res), '/Preload/DuplicateData.pak')), keys(self.ONE + self.TWO))


def mtrl_pak(res):
    """A little-endian PACK of one MTRL resource: a TOCC form, then the ADIR chunk of one 60-byte entry (Metroid Prime 4: Beyond's), then the resource"""
    entry = b'MTRL' + bytes(range(16)) + struct.pack('<IIQQQQ', 219, 219, 0x20 + 0x20 + 0x1c + 60, len(res), len(res), 0)
    adir = b'ADIR' + struct.pack('<QIII', 4 + 60, 1, 0, 0) + struct.pack('<I', 1) + entry
    return b'RFRM' + bytes(16) + b'PACK' + struct.pack('<II', 1, 1) + b'RFRM' + bytes(16) + b'TOCC' + struct.pack('<II', 4, 4) + adir + res


class ScanFile(unittest.TestCase):
    def setUp(self):
        self.tmp = Path(tempfile.mkdtemp()); self.addCleanup(lambda: __import__('shutil').rmtree(self.tmp))
        self.prog = [nvn2('vs', 40), nvn2('ps', 41)]

    def scan(self, data, name, generic):
        p = self.tmp / name; p.write_bytes(data)
        out = io.StringIO()
        with mock.patch.object(ss, 'GENERIC', generic), mock.patch.dict(os.environ, {'DM_SPLIT_NVN': ''}), contextlib.redirect_stdout(out): r = ss.scan_file((str(p), name))
        return r, out.getvalue()

    def bad_pak(self):   # an RFRM PACK whose ADIR has entries of a size rfrm_shaders does not know, holding a zstd record
        adir = b'ADIR' + struct.pack('<QIII', 4 + 44, 1, 0, 0) + struct.pack('<I', 1) + bytes(44)
        return rfrm(b'PACK', []) + adir + zstd.compress(record(self.prog))

    def test_reader_stops_generic_reads_it(self):
        (rel, uniq, pairs, extra), out = self.scan(self.bad_pak(), 'a.pak', True)
        self.assertEqual(set(uniq), keys(self.prog)); self.assertEqual(extra[0], 'generic'); self.assertIn('none of 36, 52 or 60 bytes each', extra[1])
        self.assertIn('(read by the generic program finder instead: 2 program stage(s))', out)

    def test_reader_stops_curated_profile_as_before(self):
        (rel, uniq, pairs, extra), out = self.scan(self.bad_pak(), 'a.pak', False)
        self.assertEqual((uniq, extra[0]), ({}, 'unreadable')); self.assertTrue(out.endswith('(its shaders are left out)\n'))

    def test_unfinished_generic_read_stays_unreadable(self):
        with mock.patch.object(ss, 'GEN_SNIFF', 0x80), mock.patch.object(ss, 'GEN_STREAM', 0x100):   # the record (0x5b0 bytes) is larger than either
            (_, uniq, _, extra), out = self.scan(self.bad_pak(), 'a.pak', True)
        self.assertEqual((uniq, extra[0]), ({}, 'unreadable')); self.assertIn('the generic program finder did not finish it either', extra[1])

    def test_reader_raising_inside_a_stream_keeps_the_file(self):
        # a reader that raises on a decoded stream's bytes (not a red line): that part is not finished, and a file no reader takes still reads as before
        d = junk(100) + zstd.compress(b'SARC' + bytes(60)) + junk(100, 7)
        real = ss.scan_blob
        def blob(data, label, out, *a):
            if '@' in label: raise IndexError('index out of range')
            return real(data, label, out, *a)
        with mock.patch.object(ss, 'scan_blob', side_effect=blob):
            (rel, uniq, pairs, extra), out = self.scan(d, 'y.bin', True)
        self.assertEqual((uniq, extra), ({}, {})); self.assertIn('the generic program finder did not finish: /y.bin@0x64: IndexError: index out of range', out)

    def test_damaged_stream_keeps_the_fallback_file_unreadable(self):
        g = bytearray(gzip.compress(record(self.prog))); g[-8] ^= 1
        adir = b'ADIR' + struct.pack('<QIII', 4 + 44, 1, 0, 0) + struct.pack('<I', 1) + bytes(44)
        (_, uniq, _, extra), _ = self.scan(rfrm(b'PACK', []) + adir + bytes(g), 'b.pak', True)
        self.assertEqual(extra[0], 'unreadable'); self.assertIn('shows programs and stops decoding', extra[1])

    def test_file_no_reader_takes(self):
        d = junk(200) + zstd.compress(record(self.prog)) + junk(200, 6)
        self.assertEqual(set(self.scan(d, 'x.bin', True)[0][1]), keys(self.prog))
        self.assertEqual(self.scan(d, 'x.bin', False)[0], ('x.bin', {}, set(), {}))


class Split(unittest.TestCase):
    def test_complete_survey_with_a_fallback_file(self):
        # Prepare's split of a provisional profile (split_android.py: require_complete): a file whose reader stopped and the finder read counts as read
        tmp = Path(tempfile.mkdtemp()); self.addCleanup(lambda: __import__('shutil').rmtree(tmp))
        rom = tmp / 'RomFS'; rom.mkdir()
        prog = [nvn2('vs', 50), nvn2('ps', 51)]
        adir = b'ADIR' + struct.pack('<QIII', 4 + 44, 1, 0, 0) + struct.pack('<I', 1) + bytes(44)
        (rom / 'a.pak').write_bytes(rfrm(b'PACK', []) + adir + zstd.compress(record(prog)))
        main = tmp / 'main'; main.write_bytes(b'NSO0' + bytes(0xfc))   # an NSO header of three empty segments
        out = [tmp / n for n in ('pkg', 'map.tsv', 'facts.tsv', 'pairs.tsv', 'pso.tsv')]
        code = 'import sys, shader_split; sys.argv = sys.argv[:1] + sys.argv[1:]; shader_split.main(require_complete=True)'
        r = subprocess.run([sys.executable, '-c', code, rom, main, *out], capture_output=True, text=True, cwd=REPO / 'dm/gfx/tools',
                           env=dict(os.environ, DM_GAME='010012101468C000', DM_SPLIT_GENERIC='1', J='1'))
        self.assertEqual(r.returncode, 0, r.stdout[-2000:] + r.stderr[-2000:])
        self.assertIn('[RED] 1 file(s) whose reader stopped were read by the generic program finder instead (first: /a.pak: ADIR', r.stdout)
        self.assertIn('shaders: 2 (', r.stdout)
        rows = [ln.split('\t') for ln in out[1].read_text().splitlines() if ln and not ln.startswith(('#', 'package'))]
        self.assertEqual({row[3] for row in rows}, keys(prog))
        self.assertIn('generic program finder', out[1].read_text().splitlines()[0])
        self.assertEqual(out[3].read_text().splitlines()[1:], ['\t'.join(ss.skey(*s) for s in prog)])


if __name__ == '__main__': unittest.main()
