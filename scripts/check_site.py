#!/usr/bin/env python3
"""Check local links, assets and heading fragments in generated HTML."""
import argparse
from html.parser import HTMLParser
from pathlib import Path
from urllib.parse import unquote, urlsplit


class Page(HTMLParser):
    def __init__(self, path):
        super().__init__()
        self.ids, self.links, self.duplicates = set(), [], []
        self.feed(path.read_text())

    def handle_starttag(self, tag, attrs):
        attrs = dict(attrs)
        if 'id' in attrs:
            if attrs['id'] in self.ids: self.duplicates.append(attrs['id'])
            self.ids.add(attrs['id'])
        for attr in ['href', 'src']:
            if attr in attrs: self.links.append(attrs[attr])


def check(root):
    root = root.resolve()
    pages = {path.resolve(): Page(path) for path in root.rglob('*.html')}
    errors = []
    for path, page in pages.items():
        errors.extend(f'{path.relative_to(root)}: duplicate ID {name}' for name in page.duplicates)
        for link in page.links:
            url = urlsplit(link)
            if url.scheme or url.netloc or link.startswith('data:'): continue
            target = ((root if url.path.startswith('/') else path.parent) / unquote(url.path).lstrip('/')).resolve() if url.path else path
            if not target.is_relative_to(root):
                errors.append(f'{path.relative_to(root)}: link leaves output: {link}')
                continue
            if target.is_dir(): target = target / 'index.html'
            if not target.exists(): errors.append(f'{path.relative_to(root)}: missing {link}')
            elif url.fragment and target in pages and unquote(url.fragment) not in pages[target].ids:
                errors.append(f'{path.relative_to(root)}: missing fragment {link}')
    if errors: raise SystemExit('\n'.join(errors))
    print(f'Checked {len(pages)} HTML pages: local links, fragments, assets and IDs are valid')


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('root', type=Path)
    check(parser.parse_args().root)
