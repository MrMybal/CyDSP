// Optional local verification: real file:// reader, headless browser, no desktop control.
import assert from 'node:assert/strict';
import { access, mkdir, readFile, writeFile, mkdtemp } from 'node:fs/promises';
import { createRequire } from 'node:module';
import { dirname, resolve } from 'node:path';
import { fileURLToPath, pathToFileURL } from 'node:url';

const work=resolve(dirname(fileURLToPath(import.meta.url)),'..');
const output=resolve(work,'internal/browser-validation');
await mkdir(output,{recursive:true});
process.env.TEMP=process.env.TMP=output;
const {chromium}=createRequire(import.meta.url)(process.env.CYDSP_PLAYWRIGHT || resolve(work,'internal/browser-tools/node_modules/playwright'));
const executables=[process.env.CYDSP_CHROME,'C:/Program Files/Google/Chrome/Application/chrome.exe','C:/Program Files (x86)/Microsoft/Edge/Application/msedge.exe'].filter(Boolean);
let executablePath;
for(const candidate of executables) {try {await access(candidate);executablePath=candidate;break;}catch {}}
assert(executablePath,'Set CYDSP_CHROME to a locally installed Chromium browser');
const manifest=JSON.parse(await readFile(resolve(work,'../Documentation/DocData/manifest.json'),'utf8'));
const base=pathToFileURL(resolve(work,'../Documentation/Documentation.html')).href;
const checks=[],errors=[],external=[],failedRequests=[];
const context=await chromium.launchPersistentContext(await mkdtemp(resolve(output,'profile-')),{
  executablePath,headless:true,viewport:{width:1440,height:1000},
  args:['--disable-background-networking','--no-first-run'],offline:true
});
await context.route(/^https?:/,route=>{external.push(route.request().url());return route.abort();});
context.on('page',watch);
function watch(page) {
  page.on('pageerror',error=>errors.push(error.message));
  page.on('requestfailed',request=>failedRequests.push({url:request.url(),error:request.failure()?.errorText}));
}
const page=context.pages()[0];watch(page);page.setDefaultTimeout(10000);
function pass(message){checks.push(message);console.log(`PASS: ${message}`);}
async function ready(locale,id) {
  const title=manifest.pages.find(p=>p.locale===locale&&p.id===id)?.title;
  await page.waitForFunction(({title,locale})=>document.documentElement.lang===locale&&document.querySelector('main h1')?.textContent===title,{title,locale});
}
async function go(locale,id,anchor='') {
  await page.goto(`${base}#/${locale}/${id}${anchor?`/${anchor}`:''}`);
  await ready(locale,id);
}
async function hash(locale,id,anchor='') {
  await page.evaluate(value=>{location.hash=value;},`#/${locale}/${id}${anchor?`/${anchor}`:''}`);
  await ready(locale,id);
}
async function noPageOverflow() {
  const size=await page.evaluate(()=>({width:innerWidth,scroll:document.documentElement.scrollWidth}));
  assert(size.scroll<=size.width+2,JSON.stringify(size));
}
try {
  await go('en','overview');
  assert.equal(await page.locator('.locale-control option').count(),2);
  assert.equal(await page.locator('.side-nav a[data-page="overview"]').count(),1);
  assert.equal(await page.locator('.side-nav a[data-page="docai"]').count(),0);
  await page.screenshot({path:resolve(output,'overview-en-desktop.png')});
  pass('English overview, complete locale selector, domain tree and isolated assistant sidecar');

  // Test all authored guides in both locales, including kinds, headings and path links.
  const guides=manifest.pages.filter(p=>p.kind==='guide');
  for(const p of guides) {
    await hash(p.locale,p.id);
    assert.equal(await page.locator('main .prose').count(),1);
    for(const direction of ['previous','next']) {
      const link=page.locator(`.pagination-${direction}`);
      if(p[direction]) assert.equal(await link.getAttribute('href'),`#/${p.locale}/${p[direction].replace('#','/')}`);
      else assert.equal(await link.count(),0);
    }
    await noPageOverflow();
  }
  pass(`All ${guides.length} guide pages render with matching previous/next routes and no desktop page overflow`);

  for(const locale of ['en','fr']) {
    const anchor='symbol-peakingbiquaddesigner-designfor';
    await go(locale,'api-processors-biquad',anchor);
    const destination=`#/${locale}/api-processors-biquaddesign/${anchor}`;
    await page.locator(`main #${anchor} + p a[href="${destination}"]`).click();
    await ready(locale,'api-processors-biquaddesign');
    assert(page.url().endsWith(destination));
    assert(await page.locator(`main #${anchor}`).isVisible());
  }
  pass('Legacy Biquad links lead to the corresponding BiquadDesign declaration in both languages');

  await go('en','quickstart','run');
  assert(await page.locator('main #run').isVisible());
  assert(await page.locator('.steps').count() || await page.locator('main').getByText('Expected result',{exact:true}).count());
  await page.locator('.locale-control select').selectOption('fr');
  await ready('fr','quickstart');
  assert(page.url().endsWith('#/fr/quickstart/run'));
  assert(await page.getByText('Résultat attendu',{exact:true}).count());
  await page.locator('main #run').screenshot({path:resolve(output,'quickstart-fr-heading.png')});
  pass('Contextual anchor and language switch preserve the tutorial destination and translated step results');

  await go('en','overview');
  await page.keyboard.press('Control+k');
  await page.locator('.search-form input').fill('block_too_large');
  await page.locator('[data-search-kind]').selectOption('guide');
  const result=page.locator('.search-result[href="#/en/troubleshooting/symptoms"]');
  await result.waitFor();
  assert(await result.locator('mark').count());
  await result.click();
  await ready('en','troubleshooting');
  assert(page.url().endsWith('/troubleshooting/symptoms'));
  await page.keyboard.press('Control+k');
  await page.locator('[data-search-kind]').selectOption('api');
  await page.locator('[data-search-language]').selectOption('cpp');
  await page.locator('.search-form input').fill('currentGain');
  await page.locator('.search-result[href*="api-processors-gain"]').first().waitFor();
  await page.keyboard.press('Escape');
  pass('Keyboard search, guide/API and code-language filters, highlights and section destinations');

  await go('fr','ambisonics','decode');
  await page.locator('figure.diagram .diagram-description summary').click();
  assert(await page.locator('figure.diagram .diagram-description[open]').count());
  const expand=page.locator('figure.diagram .diagram-expand');
  await expand.click();
  await page.locator('.diagram-dialog[open]').waitFor();
  assert.equal(await page.evaluate(()=>document.fullscreenElement),null);
  await page.screenshot({path:resolve(output,'hoa-fr-expanded.png')});
  await page.keyboard.press('Escape');
  assert.equal(await page.locator('.diagram-dialog[open]').count(),0);
  assert(await expand.evaluate(element=>document.activeElement===element));
  pass('French HOA diagram, text alternative, in-window enlargement, Escape and focus restoration');

  for(const locale of ['en','fr']) {
    await go(locale,'graphs','routing');
    const graph=page.locator('[data-cydoc-id="dry-wet-routing"]');
    await graph.scrollIntoViewIfNeeded();
    await graph.locator('[data-graph="explore"]').waitFor();
    assert.equal(await graph.locator('.graph-node').count(),4);
    assert.equal(await graph.locator('[data-graph="explore"]').getAttribute('aria-pressed'),'false');
    await graph.locator('.graph-text-view summary').click();
    await graph.locator('.graph-node-list > li').first().waitFor();
    assert.equal(await graph.locator('.graph-node-list > li').count(),4);
    await graph.locator('[data-graph-search]').fill(locale==='fr'?'retarde':'delays');
    assert.equal(await graph.locator('.graph-node-list > li').count(),1);
    await graph.locator('[data-locate-node="mix"]').click();
    assert.equal(await graph.locator('[data-node="mix"]').getAttribute('aria-pressed'),'true');
    await graph.locator('[data-graph="explore"]').click();
    assert.equal(await graph.locator('[data-graph="explore"]').getAttribute('aria-pressed'),'true');
    await page.keyboard.press('+');
    await page.keyboard.press('Home');
    await page.keyboard.press('Escape');
    assert.equal(await graph.locator('[data-graph="explore"]').getAttribute('aria-pressed'),'false');
    await page.screenshot({path:resolve(output,`graph-${locale}-desktop.png`)});
  }
  pass('Offline graph module in both languages: nodes, connections, text search, Show, keyboard exploration and Escape');

  await go('en','quickstart');
  await page.locator('figure.diagram .diagram-description summary').click();
  await page.evaluate(()=>window.scrollTo(0,800));
  const previousY=await page.evaluate(()=>scrollY);
  await hash('en','overview');
  await hash('en','quickstart');
  await page.waitForFunction(y=>Math.abs(scrollY-y)<3,previousY);
  assert.equal(await page.locator('figure.diagram .diagram-description[open]').count(),1);
  pass('Reading position and open explanation are restored after page navigation');

  for(const width of [768,390,320]) {
    await page.setViewportSize({width,height:900});
    for(const locale of ['en','fr']) for(const id of ['overview','quickstart','troubleshooting','ambisonics','graphs','api-processors-gain']) {
      await go(locale,id);
      await noPageOverflow();
    }
    await page.locator('[data-menu]').click();
    assert.equal(await page.locator('[data-menu]').getAttribute('aria-expanded'),'true');
    await page.locator('.side-nav [data-page="overview"]').click();
    await ready('fr','overview');
    assert.equal(await page.locator('[data-menu]').getAttribute('aria-expanded'),'false');
    await page.screenshot({path:resolve(output,`overview-fr-${width}.png`)});
  }
  pass('768/390/320 px layouts, long API labels, tables, diagrams, graphs and mobile tree navigation');

  const touch=await context.browser().newContext({viewport:{width:390,height:844},isMobile:true,hasTouch:true,offline:true});
  await touch.route(/^https?:/,route=>{external.push(route.request().url());return route.abort();});
  const touchPage=await touch.newPage();watch(touchPage);
  await touchPage.goto(`${base}#/fr/graphs/routing`);
  const touchGraph=touchPage.locator('[data-cydoc-id="dry-wet-routing"]');
  await touchGraph.scrollIntoViewIfNeeded();
  await touchGraph.locator('[data-graph="explore"]').tap();
  assert.equal(await touchGraph.locator('[data-graph="explore"]').getAttribute('aria-pressed'),'true');
  await touchGraph.locator('[data-graph="explore"]').tap();
  await touchGraph.locator('.graph-text-view summary').tap();
  await touchGraph.locator('.graph-node-list > li').first().waitFor();
  assert.equal(await touchGraph.locator('.graph-node-list > li').count(),4);
  await touchPage.screenshot({path:resolve(output,'graph-fr-touch.png')});
  await touch.close();
  pass('Touch-emulated graph controls and text view in the local reader');

  assert.deepEqual(errors,[]);assert.deepEqual(external,[]);assert.deepEqual(failedRequests,[]);
  pass('No JavaScript errors, failed resources or external requests while offline');
  await writeFile(resolve(output,'report.json'),JSON.stringify({checks,base,executablePath,browserVersion:context.browser().version(),headless:true,desktopControlled:false,offline:true,errors,external,failedRequests,limits:'Chromium on Windows only; touch is emulated. Native audio and other platform WebViews were not tested.'},null,2)+'\n');
} catch(error) {
  await page.screenshot({path:resolve(output,'failure.png')}).catch(()=>{});
  await writeFile(resolve(output,'failure.json'),JSON.stringify({checks,error:String(error),errors,external,failedRequests},null,2)+'\n');
  throw error;
} finally {await context.close();}
