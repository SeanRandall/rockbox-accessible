"""Host tests for the bounded Talkbox TSV pronunciation dictionary."""
import ctypes as c
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]


class DictionaryTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.temp = tempfile.TemporaryDirectory(prefix="rockbox-tts-dictionary-")
        output = Path(cls.temp.name) / ("dictionary.dll" if __import__("os").name == "nt" else "dictionary.so")
        command = ["cc", "-std=c99", "-Wall", "-Wextra", "-Werror", "-pedantic",
                   "-shared", "-fPIC", "-I", str(ROOT / "apps"),
                   str(ROOT / "apps/tts_dictionary.c"),
                   str(ROOT / "tools/tests/fixtures/tts_dictionary_fixture.c"),
                   "-o", str(output)]
        subprocess.run(command, check=True)
        cls.lib = c.CDLL(str(output))
        cls.lib.dictionary_fixture_load.argtypes = [c.c_char_p]
        cls.lib.dictionary_fixture_apply.argtypes = [c.c_char_p, c.c_void_p,
                                                       c.c_size_t, c.POINTER(c.c_size_t)]
        cls.lib.dictionary_fixture_count.restype = c.c_size_t

    @classmethod
    def tearDownClass(cls):
        cls.temp.cleanup()

    def apply(self, source, capacity=256):
        output = c.create_string_buffer(capacity)
        offsets = (c.c_size_t * capacity)()
        self.assertEqual(self.lib.dictionary_fixture_apply(source.encode(), output,
                                                            capacity, offsets), 1)
        return output.raw[:len(output.value)], list(offsets[:len(output.value) + 1])

    def test_words_longest_match_and_offsets(self):
        rules = b"read\tred\nreading\treeding\nUSB\tu-s-b\n"
        self.assertEqual(self.lib.dictionary_fixture_load(rules), 1)
        self.assertEqual(self.lib.dictionary_fixture_count(), 3)
        text, offsets = self.apply("reading USB bread")
        self.assertEqual(text, b"reeding u-s-b bread")
        self.assertEqual(offsets[0], 0)
        self.assertEqual(offsets[8], 8)
        self.assertEqual(offsets[-1], len("reading USB bread"))

    def test_literal_unicode_and_control_escape(self):
        rules = "“\t\\x015P\tliteral\n”\t\\x015P\tliteral\n".encode()
        self.assertEqual(self.lib.dictionary_fixture_load(rules), 1)
        text, _ = self.apply("“quoted”")
        self.assertEqual(text, b"\x015Pquoted\x015P")

    def test_case_insensitive_and_escape_sequences(self):
        self.assertEqual(self.lib.dictionary_fixture_load(
            b"hello\tline\\nnext\tword,nocase\n"), 1)
        self.assertEqual(self.apply("HELLO!")[0], b"line\nnext!")

    def test_invalid_file_is_atomic_and_overflow_is_reported(self):
        self.assertEqual(self.lib.dictionary_fixture_load(b"good\tfine\n"), 1)
        self.assertEqual(self.lib.dictionary_fixture_load(b"missing tab\n"), 0)
        self.assertEqual(self.lib.dictionary_fixture_count(), 0)
        self.assertEqual(self.lib.dictionary_fixture_load(b"x\t123456789\tliteral\n"), 1)
        output = c.create_string_buffer(4)
        offsets = (c.c_size_t * 4)()
        self.assertEqual(self.lib.dictionary_fixture_apply(b"x", output, 4, offsets), 0)


if __name__ == "__main__":
    unittest.main()
