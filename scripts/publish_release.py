#!/usr/bin/env python3
"""Publish the built debug APK to the rolling release (GitHub REST API)."""
import json
import os
import sys
import urllib.error
import urllib.request

TOK = os.environ['GH_TOKEN']
REPO = os.environ.get('GH_REPO', 'ylh440104/HOA')
TAG = 'amcl-compat-latest'
PATH = 'out/HOA-amcl-debug.apk'


def api(method, url, data=None, raw=None, ctype='application/vnd.github+json'):
    body = raw if raw is not None else (
        json.dumps(data).encode() if data is not None else None)
    req = urllib.request.Request(url, data=body, method=method)
    req.add_header('Authorization', 'token ' + TOK)
    req.add_header('Accept', 'application/vnd.github+json')
    req.add_header('Content-Type', ctype)
    try:
        return urllib.request.urlopen(req, timeout=600).read()
    except urllib.error.HTTPError as err:
        sys.stderr.write('HTTP %s %s\n' % (err.code, err.read().decode()[:400]))
        raise


if not os.path.exists(PATH):
    sys.stderr.write('missing %s\n' % PATH)
    sys.exit(1)

# remove any previous release with this tag (and its tag ref)
try:
    old = json.loads(api('GET', 'https://api.github.com/repos/%s/releases/tags/%s' % (REPO, TAG)))
    api('DELETE', 'https://api.github.com/repos/%s/releases/%d' % (REPO, old['id']))
    print('deleted previous release')
except Exception:
    print('no previous release')

rel = json.loads(api('POST', 'https://api.github.com/repos/%s/releases' % REPO, {
    'tag_name': TAG,
    'name': 'HOA AMCL compat (latest)',
    'body': 'Auto-published build (%s)' % os.environ.get('GITHUB_SHA', '?'),
}))
print('release id', rel['id'])

data = open(PATH, 'rb').read()
up = json.loads(api(
    'POST',
    'https://uploads.github.com/repos/%s/releases/%d/assets?name=HOA-amcl-debug.apk'
    % (REPO, rel['id']),
    raw=data, ctype='application/octet-stream'))
print('uploaded', up['name'], up['size'], up['browser_download_url'])
