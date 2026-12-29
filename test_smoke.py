import unittest
from smoke import evaluate


class Checks(unittest.TestCase):
    def setUp(self):
        self.events = [{"width": 640, "height": 480},
                       {"posted": [446, 446]}, {"posted": [446, 350]}]
        for ms, fingerprint in [(32000, "a"), (36000, "b"), (37000, "b"),
                                (42000, "c"), (43000, "d"), (44000, "e")]:
            self.events.append(dict(file="synthetic", ms=ms, colors=16,
                                    black=30000, hash=fingerprint))

    def test_pass(self):
        self.assertTrue(all(evaluate(self.events).values()))

    def test_crop(self):
        self.events[0]["width"] = 630
        self.assertFalse(evaluate(self.events)["client"])

    def test_palette(self):
        self.events[3].update(black=115251, colors=12)
        self.assertFalse(evaluate(self.events)["title_palette"])

    def test_frozen(self):
        for e in self.events[-3:]:
            e["hash"] = "c"
        self.assertFalse(evaluate(self.events)["motion"])

    def test_missed_click(self):
        del self.events[1]
        self.assertFalse(evaluate(self.events)["input"])

    def test_empty(self):
        self.assertFalse(any(evaluate([]).values()))


if __name__ == "__main__":
    unittest.main()
