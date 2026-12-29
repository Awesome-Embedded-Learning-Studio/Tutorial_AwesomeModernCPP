#!/usr/bin/env python3
"""
Frontmatter Validation Script for Tutorial Articles

Validates that all markdown articles have proper frontmatter with required fields.
Usage: python scripts/validate_frontmatter.py
"""

import re
import sys
from pathlib import Path
from typing import Dict, List, Set, Tuple

# Valid tags taxonomy —— 单一数据源在 scripts/tags.py(与 check_quality.py 共享)
from tags import VALID_TAGS

VALID_DIFFICULTY = {'beginner', 'intermediate', 'advanced'}
VALID_STATUS_VARIANTS = {'polishing', 'draft', 'verified'}
VALID_CPP_STANDARDS = {'11', '14', '17', '20', '23', '26'}

# Lecture note specific fields (vol10-open-lecture-notes)
VALID_CONFERENCES = {'cppcon', 'cppnow', 'meetingpp', 'course', 'blog'}
LECTURE_NOTE_OPTIONAL_FIELDS = {
    'conference', 'conference_year', 'talk_title', 'speaker',
    'video_bilibili', 'video_youtube', 'slides_url',
}

# Required fields for articles
REQUIRED_FIELDS = {'title', 'chapter', 'order'}
RECOMMENDED_FIELDS = {'description', 'tags'}


class FrontmatterValidator:
    def __init__(self, tutorial_dir: Path):
        self.tutorial_dir = tutorial_dir
        self.errors: List[str] = []
        self.warnings: List[str] = []
        self.stats = {
            'total': 0,
            'valid': 0,
            'with_errors': 0,
            'with_warnings': 0
        }

    _yaml_warning_printed = False

    def parse_frontmatter(self, content: str) -> Tuple[Dict, bool]:
        """Parse YAML frontmatter from markdown content."""
        match = re.match(r'^---\s*\n(.*?)\n---\s*\n(.*)', content, re.DOTALL)
        if not match:
            return {}, False

        try:
            import yaml
            frontmatter = yaml.safe_load(match.group(1))
            return frontmatter if frontmatter else {}, True
        except ImportError:
            if not self._yaml_warning_printed:
                self._yaml_warning_printed = True
                venv_python = Path(__file__).parent.parent / '.venv' / 'bin' / 'python'
                print(
                    "Warning: PyYAML not installed — YAML frontmatter validation skipped.\n"
                    "  Install it with:\n"
                    f"    {venv_python} -m pip install pyyaml\n"
                    "  Or if no venv exists yet:\n"
                    "    python -m venv .venv && .venv/bin/pip install pyyaml"
                )
            return {}, True
        except Exception as e:
            return {}, False

    def validate_field_types(self, frontmatter: Dict, filepath: Path):
        """Validate field types and values."""
        # Validate chapter
        if 'chapter' in frontmatter:
            chapter = frontmatter['chapter']
            if not isinstance(chapter, int) or chapter < 0 or chapter > 100:
                self.errors.append(f"{filepath}: Invalid chapter value: {chapter}")

        # Validate order
        if 'order' in frontmatter:
            order = frontmatter['order']
            if not isinstance(order, int) or order < 0:
                self.errors.append(f"{filepath}: Invalid order value: {order}")

        # Validate difficulty
        if 'difficulty' in frontmatter:
            difficulty = frontmatter['difficulty']
            if difficulty not in VALID_DIFFICULTY:
                self.errors.append(
                    f"{filepath}: Invalid difficulty: {difficulty}. "
                    f"Must be one of {VALID_DIFFICULTY}"
                )

        # Validate cpp_standard
        if 'cpp_standard' in frontmatter:
            std = frontmatter['cpp_standard']
            if isinstance(std, list):
                for s in std:
                    if str(s) not in VALID_CPP_STANDARDS:
                        self.errors.append(
                            f"{filepath}: Invalid C++ standard: {s}. "
                            f"Valid values: {VALID_CPP_STANDARDS}"
                        )
            elif str(std) not in VALID_CPP_STANDARDS:
                self.errors.append(f"{filepath}: Invalid C++ standard: {std}")

        # Validate tags
        if 'tags' in frontmatter:
            tags = frontmatter['tags']
            if isinstance(tags, list):
                for tag in tags:
                    if tag not in VALID_TAGS:
                        self.warnings.append(
                            f"{filepath}: Unknown tag: '{tag}'. "
                            f"Consider adding it to VALID_TAGS if appropriate."
                        )

        # Validate current_status (optional; string or {title, detail?, variant?, icon?})
        if 'current_status' in frontmatter:
            cs = frontmatter['current_status']
            ok = False
            if isinstance(cs, str) and cs.strip():
                ok = True
            elif isinstance(cs, dict):
                title = cs.get('title')
                if isinstance(title, str) and title.strip():
                    ok = True
                    variant = cs.get('variant', 'polishing')
                    if variant not in VALID_STATUS_VARIANTS:
                        self.errors.append(
                            f"{filepath}: Invalid current_status.variant: '{variant}'. "
                            f"Must be one of {sorted(VALID_STATUS_VARIANTS)}"
                        )
                else:
                    self.errors.append(
                        f"{filepath}: current_status as a mapping requires a non-empty 'title'."
                    )
            if not ok and not self.errors:
                self.errors.append(
                    f"{filepath}: Invalid current_status: must be a non-empty string "
                    f"or a mapping with 'title'."
                )

    def validate_lecture_note_fields(self, frontmatter: Dict, filepath: Path):
        """Validate lecture note specific fields (vol10-open-lecture-notes)."""
        parts = filepath.parts
        is_lecture_note = 'vol10-open-lecture-notes' in parts

        if not is_lecture_note:
            return

        # Validate conference value if present
        if 'conference' in frontmatter:
            conf = frontmatter['conference']
            if conf not in VALID_CONFERENCES:
                self.errors.append(
                    f"{filepath}: Invalid conference: '{conf}'. "
                    f"Must be one of {VALID_CONFERENCES}"
                )

        # Validate conference_year is a reasonable year
        if 'conference_year' in frontmatter:
            year = frontmatter['conference_year']
            if not isinstance(year, int) or year < 1990 or year > 2030:
                self.errors.append(
                    f"{filepath}: Invalid conference_year: {year}"
                )

        # Validate video URLs are strings
        for url_field in ('video_bilibili', 'video_youtube', 'slides_url'):
            if url_field in frontmatter:
                val = frontmatter[url_field]
                if not isinstance(val, str):
                    self.errors.append(
                        f"{filepath}: {url_field} must be a string, got {type(val).__name__}"
                    )

    def validate_file(self, filepath: Path) -> bool:
        """Validate a single markdown file."""
        self.stats['total'] += 1

        content = filepath.read_text(encoding='utf-8')
        frontmatter, has_frontmatter = self.parse_frontmatter(content)

        if not has_frontmatter:
            # 免检文件(index/tags/bookmarks/README/images)在文件收集阶段已被过滤,
            # 走到这里还缺 frontmatter 的是正式文章(如周页面投稿裸稿),必须拦下
            self.errors.append(f"{filepath}: No frontmatter found (required: {', '.join(sorted(REQUIRED_FIELDS))})")
            self.stats['with_errors'] += 1
            return False

        # Check required fields
        missing = REQUIRED_FIELDS - set(frontmatter.keys())
        if missing:
            self.errors.append(
                f"{filepath}: Missing required fields: {', '.join(missing)}"
            )

        # Check for recommended fields
        missing_recommended = RECOMMENDED_FIELDS - set(frontmatter.keys())
        if missing_recommended:
            self.warnings.append(
                f"{filepath}: Missing recommended fields: {', '.join(missing_recommended)}"
            )

        # Validate field types
        self.validate_field_types(frontmatter, filepath)

        # Validate lecture note specific fields
        self.validate_lecture_note_fields(frontmatter, filepath)

        # Count results
        if any(str(filepath) in e for e in self.errors):
            self.stats['with_errors'] += 1
        elif any(str(filepath) in w for w in self.warnings):
            self.stats['with_warnings'] += 1
        else:
            self.stats['valid'] += 1

        return len([e for e in self.errors if str(filepath) in e]) == 0

    def run(self) -> bool:
        """Run validation on all markdown files in tutorial directory."""
        md_files = list(self.tutorial_dir.rglob('*.md'))

        # Planning pages are not course articles; check_links.py still checks them.
        skip_names = {'index.md', 'tags.md', 'bookmarks.md', 'README.md'}
        skip_dir_parts = {'images'}
        planning_dir = self.tutorial_dir / 'todo'
        md_files = [
            f for f in md_files
            if f.name not in skip_names
            and not any(part in skip_dir_parts for part in f.parts)
            and not f.is_relative_to(planning_dir)
            and not f.is_relative_to(self.tutorial_dir / 'meta')
        ]

        print(f"Validating {len(md_files)} markdown files...")
        print()

        for filepath in md_files:
            self.validate_file(filepath)

        self.print_summary()
        return self.stats['with_errors'] == 0

    def print_summary(self):
        """Print validation summary."""
        print("=" * 60)
        print("Validation Summary")
        print("=" * 60)
        print(f"Total files checked: {self.stats['total']}")
        print(f"Valid:              {self.stats['valid']}")
        print(f"With warnings:      {self.stats['with_warnings']}")
        print(f"With errors:        {self.stats['with_errors']}")
        print()

        if self.warnings:
            print("Warnings:")
            print("-" * 60)
            for warning in self.warnings[:10]:  # Show first 10
                print(f"  ⚠ {warning}")
            if len(self.warnings) > 10:
                print(f"  ... and {len(self.warnings) - 10} more warnings")
            print()

        if self.errors:
            print("Errors:")
            print("-" * 60)
            for error in self.errors[:10]:  # Show first 10
                print(f"  ✗ {error}")
            if len(self.errors) > 10:
                print(f"  ... and {len(self.errors) - 10} more errors")
            print()

        if self.stats['with_errors'] == 0:
            print("✓ All files passed validation!")
        else:
            print("✗ Some files have errors. Please fix them before committing.")


def main():
    script_dir = Path(__file__).parent
    project_root = script_dir.parent
    tutorial_dir = project_root / 'documents'

    if not tutorial_dir.exists():
        print(f"Error: Tutorial directory not found: {tutorial_dir}")
        sys.exit(1)

    validator = FrontmatterValidator(tutorial_dir)
    success = validator.run()

    sys.exit(0 if success else 1)


if __name__ == '__main__':
    main()
