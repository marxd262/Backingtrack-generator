// Checks that a folder with the program (Task 34d) needs nothing of a compiler's runtime from the machine it is copied to:
//   node native/tools/imports-check.mjs [folder]   (default: the folder of the built program)
// Every .exe and .dll in the folder is read with the toolset's dumpbin (found through vswhere, as native/build.ps1 finds CMake), and so is every
// file in the folder that they import, until nothing new comes. An import is fine when it is
//   - a Windows API set (api-ms-win-*, ext-ms-*; the Universal CRT's api-ms-win-crt-* too: it is part of Windows 10 and 11), or
//   - a file beside the program, or
//   - not of a compiler's runtime and a file in %SystemRoot%\System32 (looking into System32 cannot decide the runtime's own files: the
//     redistributable is installed on a machine that builds, so those must be beside the program).
// shortcut: only the PE import tables (static and delay-load) are read; a DLL the program loads by name at run time (LoadLibrary) is not seen,
// upgrade: when one of the program's own DLLs is found to load a runtime file that way.
// shortcut: "of Windows itself" is decided by this machine's System32, so a DLL that another program installed there passes, upgrade: when the
// check must hold for a machine other than the one that builds (then a list of Windows' own DLLs, or a clean Windows image, is needed).
import { spawnSync } from 'node:child_process';
import { existsSync, readdirSync } from 'node:fs';
import { join } from 'node:path';

// a digit after the family's name: Windows' own msvcp_win.dll, mfcore.dll, atl.dll and atlthunk.dll are not the compiler's runtime
const RUNTIME = /^(msvcp\d|vcruntime\d|concrt\d|vcomp\d|vccorlib\d|vcamp\d|mfcm?\d|atl\d|ucrtbased|libgcc|libstdc\+\+|libwinpthread|msvcr\d)/i;
const SET = /^(api-ms-win-|ext-ms-)/i;

const dumpbin = () => {
  const vswhere = join(process.env['ProgramFiles(x86)'] ?? 'C:\\Program Files (x86)', 'Microsoft Visual Studio/Installer/vswhere.exe');
  if (!existsSync(vswhere)) throw new Error(`vswhere.exe not found at ${vswhere}: Visual Studio's installer is needed to find dumpbin.exe`);
  const found = spawnSync(vswhere, ['-latest', '-products', '*', '-find', 'VC\\Tools\\MSVC\\**\\bin\\Hostx64\\x64\\dumpbin.exe'], { encoding: 'utf8' });
  // the newest toolset by the numbers of its version folder (14.9 is older than 14.52)
  const version = (p) => (/MSVC[\\/]([\d.]+)[\\/]/i.exec(p)?.[1] ?? '0').split('.').map(Number);
  const newer = (a, b) => { const [x, y] = [version(a), version(b)]; for (let i = 0; i < Math.max(x.length, y.length); i++) if ((x[i] ?? 0) !== (y[i] ?? 0)) return (x[i] ?? 0) - (y[i] ?? 0); return 0; };
  const path = found.stdout.split(/\r?\n/).filter(Boolean).sort(newer).at(-1);
  if (!path) throw new Error('dumpbin.exe not found: vswhere finds no toolset (Visual Studio component "MSVC v14x x64/x86 build tools")');
  return path;
};

// the DLLs a file imports, by the names it writes (the static and the delay-load ones: one name per line, indented)
const importsOf = (tool, file) => {
  const run = spawnSync(tool, ['/nologo', '/dependents', file], { encoding: 'utf8' });
  if (run.status !== 0) throw new Error(`dumpbin failed on ${file}: ${run.stdout}${run.stderr}`.trim());
  return run.stdout.split(/\r?\n/).map((l) => l.trim()).filter((l) => /^[^\s:]+\.dll$/i.test(l));
};

// returns the problems: [{ file, import, why }]; `files` is what was read
export const checkImports = (folder) => {
  const tool = dumpbin();
  const system = join(process.env.SystemRoot ?? 'C:\\Windows', 'System32');
  const beside = new Set(readdirSync(folder).filter((n) => /\.(exe|dll)$/i.test(n)).map((n) => n.toLowerCase()));
  const roots = readdirSync(folder, { recursive: true }).filter((n) => /\.(exe|dll)$/i.test(n)).map((n) => join(folder, n));
  if (!roots.length) throw new Error(`no .exe or .dll in ${folder}: nothing to check (is this the program's folder?)`);
  const seen = new Set(), problems = [], queue = [...roots], files = [];
  while (queue.length) {
    const file = queue.shift();
    if (seen.has(file.toLowerCase())) continue;
    seen.add(file.toLowerCase());
    files.push(file.slice(folder.length + 1));
    for (const name of importsOf(tool, file)) {
      const lower = name.toLowerCase();
      if (SET.test(name)) continue;
      if (beside.has(lower)) { queue.push(join(folder, name)); continue; }
      if (RUNTIME.test(name)) problems.push({ file: file.slice(folder.length + 1), import: name, why: `a compiler's runtime file, not beside the program` });
      else if (!existsSync(join(system, name))) problems.push({ file: file.slice(folder.length + 1), import: name, why: 'not beside the program and not in System32' });
    }
  }
  return { problems, files };
};

if (import.meta.filename === process.argv[1]) {
  const folder = process.argv[2] ?? join(import.meta.dirname, '../build/app/BackingtrackApp_artefacts/Release/Standalone');
  const { problems, files } = checkImports(folder);
  console.log(`read ${files.length} files in ${folder}: ${files.join(', ')}`);
  for (const p of problems) console.log(`MISSING ${p.import} (imported by ${p.file}): ${p.why}`);
  console.log(problems.length ? `imports-check: ${problems.length} imports need the machine` : 'imports-check: nothing of a runtime is needed from the machine');
  process.exitCode = problems.length ? 1 : 0;
}
