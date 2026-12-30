"""Regression checks for English pages sharing media with their source volume."""

from pathlib import Path
from tempfile import TemporaryDirectory
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from check_quality import ImageReferenceChecker, InternalLinkChecker, Report


class MirroredAssetsTest(unittest.TestCase):
    def setUp(self):
        scratch = TemporaryDirectory()
        self.addCleanup(scratch.cleanup)
        self.root = Path(scratch.name).resolve()
        self.source = self.root / 'vol8-domains'
        self.english = self.root / 'en' / 'vol8-domains'
        (self.source / 'images').mkdir(parents=True)
        (self.english / 'chapter').mkdir(parents=True)
        self.article = self.english / 'chapter' / 'intro.md'

    def check(self, content):
        report = Report()
        for checker in (InternalLinkChecker, ImageReferenceChecker):
            checker(self.root).check(self.article, content, {}, report)
        return report

    def test_volume_assets_are_available_in_english(self):
        (self.source / 'images' / 'screen.png').touch()
        (self.source / 'images' / 'demo.webm').touch()
        report = self.check('![Screen](../images/screen.png)\n<video src="../images/demo.webm"></video>')
        self.assertEqual(report.total_issues, 0)

    def test_local_image_takes_precedence_for_size_checks(self):
        (self.source / 'images' / 'screen.png').touch()
        (self.english / 'images').mkdir()
        with (self.english / 'images' / 'screen.png').open('wb') as image:
            image.truncate(3 * 1024 * 1024)
        report = self.check('![Screen](../images/screen.png)')
        self.assertEqual(len(report.warnings), 1)
        self.assertIn('Large image', report.warnings[0].message)

    def test_no_fallback_for_articles_or_missing_media(self):
        (self.source / 'next.md').touch()
        report = self.check('[Next](../next.md)\n![Missing](../images/missing.png)')
        self.assertTrue(any('next.md' in issue.message for issue in report.errors))
        self.assertTrue(any('Image not found' in issue.message for issue in report.errors))


if __name__ == '__main__':
    unittest.main()
