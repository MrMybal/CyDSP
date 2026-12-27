# CyDSP documentation workspace

Node.js 22+ and Python 3 generate the manual; readers need neither runtime.
The public reader is ../Documentation/Documentation.html. All authoring and
maintenance instructions belong here, outside manual/en and manual/fr.

## Install the documentation toolchain

CyDoc is not substituted with a registry package of the same name. The package
manifest and lockfile use vendor/cydoc-0.2.0.tgz, built from the official CyDoc
repository at commit `9837f815cdaa67e3206f68e15d04f4700f040dbf` (main).
Read that revision's [AI guide index](https://github.com/MrMybal/CyDoc/blob/9837f815cdaa67e3206f68e15d04f4700f040dbf/ai/README.md),
UPDATE.md, INTEGRATION.md and AUTHORING.md before changing the integration.
The application instructions in ../AGENTS.md continue to apply.

Use an upstream checkout under internal/upstream, run `npm ci --ignore-scripts`
and `npm run build`, then `npm pack --ignore-scripts --pack-destination` with
this workspace's absolute vendor directory. Keep all caches under internal/.
The archive and node_modules are ignored; retain the archive as a separate build
input. toolchain.json records its SHA-256; package-lock.json locks its integrity.
A rebuilt archive can differ with platform/generated inputs: review provenance
and deliberately refresh both records before using a replacement. Install with
`npm ci --ignore-scripts --legacy-peer-deps`. The exported manual needs no npm
package, Node.js, Python, network connection or server.
Only the graph reader is enabled; Three.js and the other media readers are unused.

## Author and generate

- tools/guides.py: 48 English/French usage guides.
- tools/header_notes.py: explanation and usage-guide mapping for every public header.
- api/catalog.json: Clang-extracted public declarations, defaults and header hashes.
- tools/author.py: writes source Markdown, domain sections, independent reading paths
  and explicit guide/API kinds; copies exact legal notices.
- cydoc.config.json: English default, complete French locale, optional graph reader.

Keep IDs and explicit anchors stable when moving topics. The existing overview,
installation, quickstart, contracts, integration, graphs and troubleshooting pages
form the entry path; domain guides have their own paths. The parent page controls
tree placement independently. Increment a changed guide's revision in guides.py;
its reviewed French body is emitted with the matching sourceRevision.

Run `npm run build` or `npm run check` here. Set CYDSP_PYTHON if Python is not on
PATH. Both regenerate the export, including the separate DocAI.md sidecar. Do not
edit generated manifests, viewer bundles or data.js by hand.

After a public API change, use a C++20 Clang developer environment and run
`python tools/extract_api.py --clang` with the clang-cl executable path. INCLUDE
must resolve the standard library and platform headers. The extractor does not
execute DSP code. Review its catalog and translated notes, then regenerate.

The build rejects stale header hashes or an unexpected generator/archive hash.
Verification checks 161 page pairs, all 103 public headers, declaration coverage,
page/anchor/path parity, local assets, notices and isolated assistant instructions.
Use `python tools/verify.py --baseline internal/before-0.2.0-manifest.json` to also
compare old public addresses when a pre-migration manifest has been retained.
Browser checks remain separate: `npm run check:browser` uses a local Playwright
installation and a headless Chrome/Edge executable through `file://`, with external
requests blocked. It exercises search, tree, anchors, both locales, reading paths,
diagram enlargement, graph exploration/text view and compact/touch layouts.
Set CYDSP_PLAYWRIGHT to the Playwright package directory and CYDSP_CHROME to the
browser executable if not using internal/browser-tools/node_modules/playwright
and the standard Windows Chrome/Edge locations. Install browser-test tooling only
when explicitly running this check; it is not part of production or reader builds.
For example, from this workspace install it with
`npm install --prefix internal/browser-tools --ignore-scripts --save-exact playwright@1.65.1 --cache internal/npm-cache`.
Screenshots and the check report go to internal/browser-validation/.
No commit, push, GitHub workflow or deployment is part of this generator.

## Hosted manual

The online reader is https://mrmybal.github.io/CyDSP/Documentation.html.
GitHub Pages publishes the root of the dedicated gh-pages branch. That branch
contains only the complete Documentation export, an index.html entry that keeps
the locale/page fragment, and .nojekyll. Main keeps the offline Documentation/
layout. Source changes on main do not automatically regenerate or publish Pages.

To update the site, regenerate/check the manual locally, review and scan the
complete export, then publish its contents to gh-pages with a normal fast-forward
commit. Preserve the index entry, .nojekyll and all notices. The GitHub Pages
built-in deployment serves this prebuilt static export; no custom CI or remote
compilation is used. Never publish the repository root or authoring workspace.
