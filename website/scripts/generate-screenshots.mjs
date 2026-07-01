import { mkdir, writeFile } from 'node:fs/promises';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..');
const outDir = path.join(root, 'src/assets/screenshots');

const p = {
  bg: '#1b1a18',
  surface: '#24221f',
  raised: '#2d2a26',
  border: '#3a3733',
  text: '#e8e6e3',
  muted: '#a8a39c',
  faint: '#766f67',
  accent: '#4a90d9',
  green: '#7fa650',
  amber: '#d6a13d',
  red: '#cc5b54',
  light: '#c9b58a',
  dark: '#846b45',
};

const esc = (value) => String(value)
  .replaceAll('&', '&amp;')
  .replaceAll('<', '&lt;')
  .replaceAll('>', '&gt;')
  .replaceAll('"', '&quot;');

function svg(title, body, width = 1280, height = 760) {
  return `<svg xmlns="http://www.w3.org/2000/svg" width="${width}" height="${height}" viewBox="0 0 ${width} ${height}" role="img" aria-label="${esc(title)}">
  <defs>
    <filter id="shadow" x="-20%" y="-20%" width="140%" height="140%"><feDropShadow dx="0" dy="20" stdDeviation="22" flood-color="#000" flood-opacity="0.28"/></filter>
    <style>
      .title{font:700 28px -apple-system,BlinkMacSystemFont,"Segoe UI",sans-serif;fill:${p.text}}
      .label{font:650 17px -apple-system,BlinkMacSystemFont,"Segoe UI",sans-serif;fill:${p.text}}
      .text{font:500 15px -apple-system,BlinkMacSystemFont,"Segoe UI",sans-serif;fill:${p.muted}}
      .tiny{font:500 12px -apple-system,BlinkMacSystemFont,"Segoe UI",sans-serif;fill:${p.faint}}
      .mono{font:500 15px ui-monospace,SFMono-Regular,Menlo,Consolas,monospace;fill:${p.text}}
      .panel{fill:${p.surface};stroke:${p.border};stroke-width:1.5}
      .raised{fill:${p.raised};stroke:${p.border};stroke-width:1.5}
    </style>
  </defs>
  <rect width="100%" height="100%" fill="${p.bg}"/>
  ${body}
</svg>`;
}

function frame(title, content, width = 1280, height = 760) {
  return svg(title, `
  <rect x="54" y="46" width="${width - 108}" height="${height - 92}" rx="22" class="panel" filter="url(#shadow)"/>
  <rect x="54" y="46" width="${width - 108}" height="58" rx="22" fill="${p.raised}"/>
  <circle cx="82" cy="75" r="8" fill="${p.red}"/><circle cx="108" cy="75" r="8" fill="${p.amber}"/><circle cx="134" cy="75" r="8" fill="${p.green}"/>
  <text x="166" y="84" class="label">${esc(title)}</text>
  ${content}`, width, height);
}

function board(x, y, size, markers = true) {
  const cell = size / 8;
  let out = '';
  for (let rank = 0; rank < 8; rank += 1) {
    for (let file = 0; file < 8; file += 1) {
      out += `<rect x="${x + file * cell}" y="${y + rank * cell}" width="${cell}" height="${cell}" fill="${(rank + file) % 2 === 0 ? p.light : p.dark}"/>`;
    }
  }
  if (markers) {
    out += `<rect x="${x + 4 * cell}" y="${y + 6 * cell}" width="${cell}" height="${cell}" fill="${p.accent}" opacity="0.28"/>
    <circle cx="${x + 4.5 * cell}" cy="${y + 4.5 * cell}" r="${cell * 0.13}" fill="${p.green}" opacity="0.85"/>
    <circle cx="${x + 3.5 * cell}" cy="${y + 5.5 * cell}" r="${cell * 0.13}" fill="${p.green}" opacity="0.85"/>
    <path d="M ${x + 1.5 * cell} ${y + 7.5 * cell} L ${x + 5.4 * cell} ${y + 3.6 * cell}" stroke="${p.green}" stroke-width="18" stroke-linecap="round" opacity="0.68"/>
    <path d="M ${x + 5.4 * cell} ${y + 3.6 * cell} l -38 8 l 30 28 z" fill="${p.green}" opacity="0.68"/>`;
  }
  const pieces = [
    ['♜',0,0],['♞',1,0],['♝',2,0],['♛',3,0],['♚',4,0],['♝',5,0],['♞',6,0],['♜',7,0],
    ['♟',0,1],['♟',1,1],['♟',2,1],['♟',3,1],['♟',5,1],['♟',6,1],['♟',7,1],
    ['♙',0,6],['♙',1,6],['♙',2,6],['♙',3,4],['♙',4,6],['♙',5,6],['♙',6,6],['♙',7,6],
    ['♖',0,7],['♘',1,7],['♗',2,7],['♕',3,7],['♔',4,7],['♗',5,7],['♘',6,7],['♖',7,7],
  ];
  for (const [piece, file, rank] of pieces) {
    out += `<text x="${x + file * cell + cell / 2}" y="${y + rank * cell + cell * 0.68}" text-anchor="middle" font-size="${cell * 0.62}" font-family="Georgia,serif" fill="${piece.charCodeAt(0) > 9817 ? '#171512' : '#f8f4eb'}">${piece}</text>`;
  }
  return `<g>${out}<rect x="${x}" y="${y}" width="${size}" height="${size}" fill="none" stroke="${p.border}" stroke-width="2"/></g>`;
}

function dialog(title, rows, width = 920, height = 620) {
  const rowsSvg = rows.map((row, i) => {
    const y = 150 + i * 58;
    return `<text x="114" y="${y}" class="text">${esc(row[0])}</text><rect x="318" y="${y - 28}" width="480" height="36" rx="8" class="raised"/><text x="336" y="${y - 5}" class="mono">${esc(row[1])}</text>`;
  }).join('');
  return frame(title, `<text x="104" y="144" class="title">${esc(title)}</text>${rowsSvg}<rect x="${width - 318}" y="${height - 116}" width="104" height="38" rx="18" class="raised"/><rect x="${width - 198}" y="${height - 116}" width="104" height="38" rx="18" fill="${p.accent}"/><text x="${width - 285}" y="${height - 91}" class="text">Cancel</text><text x="${width - 160}" y="${height - 91}" class="label">OK</text>`, width, height);
}

const screenshots = {
  'gui-main-window.svg': frame('Tempo · Main Window', `<rect x="80" y="126" width="170" height="518" rx="14" class="raised"/><text x="104" y="162" class="label">Move List</text><text x="104" y="199" class="mono">1. e4   c5</text><text x="104" y="228" class="mono">2. Nf3  d6</text><text x="104" y="257" class="mono">3. d4   cxd4</text>${board(290, 132, 520)}<rect x="850" y="126" width="350" height="238" rx="14" class="raised"/><text x="876" y="162" class="label">Engine Output</text><text x="876" y="204" class="mono">depth 18  +0.34  nodes 1.2M</text><text x="876" y="234" class="mono">PV: Nf3 d5 exd5 Qxd5</text><rect x="850" y="390" width="350" height="146" rx="14" class="raised"/><text x="876" y="426" class="label">Clocks</text><text x="876" y="468" class="mono">White  04:58   Black  05:00</text><rect x="850" y="560" width="350" height="84" rx="14" class="raised"/><text x="876" y="603" class="text">Mode: Human vs Engine · Ready</text>`),
  'gui-board-controls.svg': frame('Tempo · Board Controls', `${board(116, 132, 520)}<rect x="694" y="134" width="430" height="250" rx="14" class="raised"/><text x="724" y="174" class="label">Local annotations</text><text x="724" y="218" class="text">Right-drag arrows snap to square centres.</text><text x="724" y="258" class="text">Right-click toggles square highlights.</text><text x="724" y="298" class="text">Left-click clears overlays before moving.</text>`),
  'gui-new-game-dialog.svg': dialog('Tempo · New Game', [['White player','Human · Alice'],['Black player','Engine · Stockfish'],['Variant','Standard'],['Start position','Initial position'],['Time control','5 + 3'],['Adjudication','Max moves 200']]),
  'gui-engine-manager-dialog.svg': dialog('Tempo · Engine Manager', [['Executable','/opt/homebrew/bin/stockfish'],['Protocol','UCI detected'],['Name','Stockfish 17'],['Hash','128 MB'],['Threads','1'],['Status','Handshake OK']]),
  'gui-position-editor-dialog.svg': frame('Tempo · Position Editor', `<text x="92" y="148" class="label">Pieces</text>${['♔','♕','♖','♗','♘','♙','♚','♛','♜','♝','♞','♟'].map((piece, i) => `<rect x="${92 + i * 46}" y="168" width="34" height="34" rx="8" class="raised"/><text x="${109 + i * 46}" y="193" text-anchor="middle" font-size="24" font-family="Georgia,serif" fill="${i < 6 ? '#f8f4eb' : '#171512'}">${piece}</text>`).join('')}${board(92, 226, 430, false)}<rect x="92" y="680" width="720" height="40" rx="8" class="raised"/><text x="110" y="706" class="mono">rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1</text><rect x="834" y="226" width="338" height="318" rx="14" class="raised"/><text x="858" y="264" class="label">Position fields</text><text x="858" y="306" class="text">Side to move: White</text><text x="858" y="344" class="text">Variant: Standard</text><text x="858" y="382" class="text">Castling: KQkq</text><text x="858" y="420" class="text">En passant: -</text><text x="858" y="492" class="label" fill="${p.green}">Position is valid</text>`),
  'gui-preferences-dialog.svg': dialog('Tempo · Preferences', [['Theme','Warm neutral dark'],['Piece set','rhosgfx'],['Board theme','Brown texture'],['External assets','~/Tempo/assets'],['Default TC','5 + 3'],['Clock warning','30 seconds']]),
  'gui-new-tournament-dialog.svg': dialog('Tempo · New Tournament', [['Type','Round robin'],['Engines','Stockfish A, Stockfish B'],['Games','10'],['Concurrency','2'],['Time control','nodes=10000'],['Output','tournament.pgn']]),
  'tui-dashboard.svg': svg('tempo-cli TUI dashboard', `<rect x="78" y="58" width="1124" height="604" rx="18" fill="#10100f" stroke="${p.border}" filter="url(#shadow)"/><text x="116" y="112" class="mono">┌ Tempo · match · 2 engines · nodes/10000 · c=2 ┐</text><text x="116" y="158" class="mono" fill="${p.green}">RUNNING</text><text x="116" y="206" class="mono">› game  7   SF-A vs SF-B   round 1</text><text x="116" y="246" class="mono">  game  8   SF-B vs SF-A   round 1</text><text x="116" y="312" class="mono">Score  +3 −2 =1   Elo +44.1 ±92.0   LOS 74.3%</text><text x="116" y="372" class="mono">Progress  [████████████░░░░░░░░░░░░░░]  6 / 10  ETA 34s</text><text x="116" y="450" class="mono">EVENT LOG</text><text x="116" y="492" class="mono">· game 6 finished | result=1/2-1/2 | reason=max moves</text><text x="116" y="562" class="mono" fill="${p.muted}">q quit · p pause · r resume · j/k select · d details · l log · ? help</text>`, 1280, 720),
  'cli-jsonl-output.svg': svg('tempo-cli JSON Lines output', `<rect x="70" y="58" width="1140" height="504" rx="18" fill="#11100f" stroke="${p.border}" filter="url(#shadow)"/><text x="104" y="110" class="mono">$ tempo-cli match --engine cmd=./new --engine cmd=./base --tc nodes=1000 --games 2 --format jsonl</text><text x="104" y="168" class="mono" fill="${p.green}">{"type":"run_started","run_type":"match","total_games":2}</text><text x="104" y="214" class="mono">{"type":"game_started","game":{"number":1,"white":"New","black":"Base"}}</text><text x="104" y="260" class="mono">{"type":"game_finished","game":{"number":1,"result":"1-0","moves":54}}</text><text x="104" y="306" class="mono">{"type":"snapshot","completed_games":1,"running_games":1}</text><text x="104" y="352" class="mono">{"type":"run_completed","completed_games":2,"score":{"wins":1,"losses":1}}</text><text x="104" y="424" class="mono" fill="${p.muted}">PGN is written only through --pgnout. Progress and warnings stay on stderr.</text>`, 1280, 620),
};

await mkdir(outDir, { recursive: true });
await Promise.all(Object.entries(screenshots).map(([name, content]) => writeFile(path.join(outDir, name), `${content}\n`)));
console.log(`Generated ${Object.keys(screenshots).length} documentation screenshots in ${path.relative(root, outDir)}`);
