import { readdir, readFile, stat } from 'node:fs/promises';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..');
const docsDir = path.join(root, 'src/content/docs');
const markdownExtensions = new Set(['.md', '.mdx']);
const ignoredPrefixes = ['http://', 'https://', 'mailto:', '#'];

async function walk(directory) {
  const entries = await readdir(directory);
  const files = [];
  for (const entry of entries) {
    const fullPath = path.join(directory, entry);
    const info = await stat(fullPath);
    if (info.isDirectory()) {
      files.push(...await walk(fullPath));
    } else if (markdownExtensions.has(path.extname(fullPath))) {
      files.push(fullPath);
    }
  }
  return files;
}

function slugFor(filePath) {
  const relative = path.relative(docsDir, filePath).replaceAll(path.sep, '/');
  const withoutExtension = relative.replace(/\.(md|mdx)$/u, '');
  return withoutExtension === 'index' ? '/' : `/${withoutExtension}/`;
}

const files = await walk(docsDir);
const knownSlugs = new Set(files.map(slugFor));
const failures = [];
const linkPattern = /\[[^\]]+\]\(([^)]+)\)/gu;

for (const file of files) {
  const text = await readFile(file, 'utf8');
  for (const match of text.matchAll(linkPattern)) {
    const target = match[1].split('#')[0];
    if (!target || ignoredPrefixes.some((prefix) => target.startsWith(prefix))) {
      continue;
    }
    if (target.startsWith('/')) {
      if (!knownSlugs.has(target)) {
        failures.push(`${path.relative(root, file)} links to missing page ${target}`);
      }
      continue;
    }
    const resolved = path.resolve(path.dirname(file), target);
    try {
      await stat(resolved);
    } catch {
      failures.push(`${path.relative(root, file)} links to missing file ${target}`);
    }
  }
}

if (failures.length > 0) {
  console.error('Broken documentation links:');
  for (const failure of failures) {
    console.error(`- ${failure}`);
  }
  process.exit(1);
}

console.log(`Checked ${files.length} documentation files; no broken internal links found.`);
