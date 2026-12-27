"""Verify the complete CyDSP CyDoc export without executing DSP code."""
from pathlib import Path
from html.parser import HTMLParser
import argparse,hashlib,json,re
from urllib.parse import unquote, urlsplit
WORK=Path(__file__).resolve().parents[1]; ROOT=WORK.parent; OUT=ROOT/'Documentation'
class Links(HTMLParser):
    def __init__(self):super().__init__();self.links=[]
    def handle_starttag(self,tag,attrs):self.links += [(k,v) for k,v in attrs if k in ('href','src') and v]
def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--baseline', type=Path, help='Previous manifest whose public addresses must remain valid')
    args=parser.parse_args()
    config=json.loads((WORK/'cydoc.config.json').read_text(encoding='utf-8-sig'))
    data=json.loads((OUT/'DocData/manifest.json').read_text(encoding='utf-8'))
    version=re.search(r'project\(CyDSP VERSION (\S+)',(ROOT/'CMakeLists.txt').read_text()).group(1)
    assert data['version']==config['version']==version
    assert data['defaultLocale']=='en' and {x['code'] for x in data['locales']}=={'en','fr'}
    pages={(p['locale'],p['id']):p for p in data['pages']}
    en={p['id'] for p in data['pages'] if p['locale']=='en'}
    fr={p['id'] for p in data['pages'] if p['locale']=='fr'}
    assert en==fr and len(en)==161,(len(en),len(fr))
    toolchain=json.loads((WORK/'toolchain.json').read_text(encoding='utf-8'))
    for locale in ('en','fr'):
        assert 'CyDoc '+toolchain['version'] in pages[locale,'licensing']['text']
    links=0;headings=0
    for id in en:
        a=pages['en',id];b=pages['fr',id]
        assert a['text'].strip() and b['text'].strip()
        assert a['parent'] == b['parent'] if 'parent' in a else 'parent' not in b
        assert (a.get('previous'),a.get('next'),a.get('kind')) == (b.get('previous'),b.get('next'),b.get('kind')),id
        assert {h['id'] for h in a['headings']}=={h['id'] for h in b['headings']},id
        headings+=len(a['headings'])+len(b['headings'])
        assert a.get('revision')==b.get('sourceRevision'),id
        for p in (a,b):
            assert p['kind'] == ('api' if id=='api' or id.startswith('api-') else 'guide'),id
            for direction in ('previous','next'):
                if p.get(direction):
                    dest,_,anchor=p[direction].partition('#')
                    assert (p['locale'],dest) in pages,(id,direction,dest)
                    if anchor: assert anchor in {h['id'] for h in pages[p['locale'],dest]['headings']},(id,anchor)
            assert p.get('kind')!='source' and not p.get('sourcePageId'),id
            assert not any(marker in p['text'] for marker in ('\u00c3', '\u00e2\u20ac', '\u00c2\u00a9', '\u00c2\u00b7')), ('Invalid UTF-8 text',id)
            assert not any(x in p['html'] for x in ('D:\\_Project','Source Files','separation-*','Migration.fr.md'))
            html=Links();html.feed(p['html'])
            for attr,target in html.links:
                if target.startswith('#/'):
                    parts=unquote(target[2:].split('?')[0]).split('/'); assert len(parts)>=2,(id,target)
                    locale,dest=parts[:2]; assert (locale,dest) in pages,(id,target)
                    if len(parts)>2: assert parts[2] in {x['id'] for x in pages[locale,dest]['headings']} or parts[2] in pages[locale,dest].get('anchors',[]),(id,target)
                    links+=1
                elif target.startswith('doc:'):
                    dest=target[4:].split('#')[0].split('?')[0];assert (p['locale'],dest) in pages,(id,target);links+=1
                elif target.startswith(('http:','https:','mailto:','#')):continue
                elif target.startswith('assets/'):
                    assert (OUT/'DocData'/target).is_file(),target
    if args.baseline:
        baseline=json.loads(args.baseline.read_text(encoding='utf-8'))
        old_addresses=0
        for old in baseline['pages']:
            key=(old['locale'],old['id'])
            assert key in pages,('Removed page',key)
            anchors=set(old.get('anchors',[]))|{h['id'] for h in old['headings']}
            current=set(pages[key].get('anchors',[]))|{h['id'] for h in pages[key]['headings']}
            assert anchors<=current,('Removed anchors',key,anchors-current)
            old_addresses+=1+len(anchors)
        print(f'PASS: {old_addresses} previous page/section/code addresses preserved')
    catalog=json.loads((WORK/'api/catalog.json').read_text())
    headers=list((ROOT/'include/cydsp').rglob('*.h'));assert len(headers)==len(catalog['headers'])==103
    def count(items):return sum(1+count(i.get('members',[])) for i in items)
    declarations=sum(count(h['symbols']) for h in catalog['headers'])
    for h in catalog['headers']:
        assert hashlib.sha256((ROOT/'include'/h['header']).read_bytes()).hexdigest()==h['sha256']
        def public(items):
            for s in items:
                assert not re.search(r'\b(return|private|protected)\b',s['signature']),s['name']
                if 'members' in s:public(s['members'])
        public(h['symbols'])
    html=Links();html.feed((OUT/'Documentation.html').read_text())
    for attr,target in html.links:
        assert not re.match(r'^(https?:)?//',target),target
        assert (OUT/target).is_file(),target
    assert not re.search(r'<script[^>]+type=["\']module',(OUT/'Documentation.html').read_text())
    assert (OUT/'DocAI.md').is_file()
    assert all(p['id'].lower()!='docai' for p in data['pages'])
    assert not any(p.name in ('node_modules','src','include','.CyDocBuild') for p in OUT.rglob('*'))
    for name in ('CyDSP-MIT.txt','CyDoc-MIT.txt','DSPFilters.txt','FFTConvolver.txt','r8brain-free-src.txt','signalsmith-linear.txt','signalsmith-stretch.txt'):
        assert (OUT/'DocData/assets/notices'/name).is_file(),name
    notices=OUT/'DocData/assets/notices'
    assert (notices/'CyDSP-MIT.txt').read_bytes()==(ROOT/'LICENSE').read_bytes()
    assert (notices/'CyDoc-MIT.txt').read_bytes()==(WORK/'node_modules/cydoc/LICENSE').read_bytes()
    for notice in (ROOT/'third_party/licenses').glob('*.txt'):
        assert (notices/notice.name).read_bytes()==notice.read_bytes(),notice.name
    assert {p.name for p in (OUT/'DocData').glob('media-*.js')} == {'media-graph.js'}
    for p in data['pages']:
        if '<figure class="diagram">' in p['html']:
            assert 'diagram-description' in p['html'],p['id']
    # Validate help URLs without depending on the deployed website's older export.
    for locale,filename in (('en','README.md'),('fr','README.fr.md')):
        text=(ROOT/filename).read_text(encoding='utf-8')
        for route in re.findall(r'Documentation\.html(#/[^\s)"<>]+)',text):
            parts=urlsplit(route).fragment.removeprefix('/').split('/')
            assert parts[0]==locale,(filename,route)
            assert (locale,parts[1]) in pages,(filename,route)
            if len(parts)>2:
                page=pages[locale,parts[1]]
                assert unquote(parts[2]) in set(page.get('anchors',[]))|{h['id'] for h in page['headings']},(filename,route)
    report=json.loads((OUT/'DocData/translation-report.json').read_text())
    assert not report.get('missing') and not report.get('outdated') and not report.get('untracked'),report
    print(f'PASS: {len(data["pages"])} pages, {len(en)} English/French pairs, {len(headers)} headers, {declarations} public declarations, {links} internal links, {headings} paired section anchors; local scripts/assets/notices')
if __name__=='__main__':main()
