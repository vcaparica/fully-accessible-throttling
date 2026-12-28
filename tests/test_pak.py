import os, sys, unittest
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tools"))
import pak

GAME = os.environ.get("FT_GAME", "C:/Program Files (x86)/Steam/steamapps/common/Full Throttle Remastered")


class PakTest(unittest.TestCase):
    def test_reads_archive(self):
        with pak.open_pak(GAME + "/full.data") as p:
            self.assertEqual(len(p.names()), 6208)
            self.assertEqual(p.read("classic/en/ft.la1")[:4], b"LECF")
            self.assertEqual(p.read("localization/pt.uitext.info")[:4], b"\xe8\x04\x00\x00")

    def test_unknown_name_is_an_error(self):
        with pak.open_pak(GAME + "/full.data") as p:
            with self.assertRaises(KeyError):
                p.read("no/such/file")


if __name__ == "__main__":
    unittest.main()
