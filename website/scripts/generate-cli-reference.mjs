import { readFile, writeFile } from 'node:fs/promises';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..');
const dataPath = path.join(root, 'src/data/cli-reference.json');
const outputPath = path.join(root, 'src/content/docs/reference/generated-cli-reference.md');

const data = JSON.parse(await readFile(dataPath, 'utf8'));

const lines = [
  '---',
  'title: Generated CLI Reference',
  'description: Generated reference for tempo-cli commands and global flags.',
  'sidebar:',
  '  order: 6',
  '---',
  '',
  '## What you will learn',
  '',
  'This page is generated from checked-in CLI command metadata so command docs can be refreshed consistently.',
  '',
  '## Before you begin',
  '',
  `Metadata source: \`${data.generatedFrom}\`.`,
  '',
  '## Global flags',
  '',
  '| Flag | Description |',
  '| --- | --- |',
  ...data.globalFlags.map((item) => `| \`${item.flag}\` | ${item.description} |`),
  '',
  '## Commands',
  '',
];

for (const command of data.commands) {
  lines.push(
    `### \`${command.name}\``,
    '',
    command.summary,
    '',
    '```text',
    command.usage,
    '```',
    '',
  );
  if (command.required.length > 0) {
    lines.push('Required:', '', ...command.required.map((item) => `- \`${item}\``), '');
  }
  lines.push('Options:', '', ...command.options.map((item) => `- \`${item}\``), '', 'Example:', '', '```bash', command.example, '```', '');
}

lines.push(
  '## Related pages',
  '',
  '- [CLI Command Reference](/reference/cli-command-reference/)',
  '- [Output Modes](/cli/output-modes/)',
  '- [Exit Codes](/reference/exit-codes/)',
  '',
);

await writeFile(outputPath, `${lines.join('\n')}\n`);
