#!/usr/bin/env python3
"""
Run a GetDP test: gmsh, then getdp, in a copy of a directory of the sources.

The tests are declared in tests/CMakeLists.txt with getdp_test(), which calls
this script (see tests/README.md); it can also be run by hand:

    python3 run_test.py --gmsh gmsh --getdp getdp \\
        --workdir ../tutorials/01-Electrostatics --name test \\
        --gmsh-options "microstrip.geo -2" \\
        --getdp-options "microstrip.pro -solve #1 -pos #1"

The .geo and .pro files of --workdir are copied into a new temporary
directory (with the files given by --extra-files, e.g. "../Lib.pro", at the
same relative position), so that several tests can use the same directory at
the same time. gmsh is run with each command of --gmsh-options, then getdp
with each command of --getdp-options (each option can be repeated, and
commands can also be separated by " ; "; either can be empty). The test
passes if they all succeed; the temporary directory is then removed, and
otherwise kept for inspection (its path is printed).

Parallel tests: with --mpiexec and --ranks, the getdp commands are also run on
each number of ranks ("mpiexec -n N getdp ...", on the same mesh, in a copy of
the directory), and the numbers of all the text files that the run without MPI
wrote (.txt, .dat, .pos, .vtu) are compared with those of each parallel run.
The test fails if a file is missing, if two files do not hold the same number
of values, or if they differ by more than --tolerance, relative to the largest
value of their column (see compare_numbers: the columns of rounding errors
around zero in both files are not compared; --ignore leaves a file out). No
reference solution is stored: the run without MPI of the same executable is the
reference, so the test does not depend on the machine or on the version of the
solver. The results must be written in text format (no "-bin" in the getdp
options).

Reference: with --reference, a summary of the result files of the run without
MPI (for the lines of each length of each text file, their number and the
sum, the sum of the absolute values, the smallest and the largest value of
each column, and the same for the time values of a mesh-based Gmsh view) is
compared with the one stored in the given JSON file, which also holds the
numbers of nodes and elements of the meshes it was made on and a checksum of
their elements.
On the same meshes all the values must match, to --reference-tolerance. On
other meshes (another version of Gmsh, another machine) only the values whose
number does not follow the mesh are compared: their differences are printed,
and fail the test only if they exceed --loose-tolerance, if it is given
(values at points or norms of errors can change by more than 100% on the
coarse meshes of the tests). --update (or the environment variable
GETDP_TEST_UPDATE) writes the reference instead.

A test that only makes sense with some builds of getdp gives, with
--requires, a text that "getdp -info" must print (e.g. "real arithmetic");
otherwise the test is skipped (exit code 77, see SKIP_RETURN_CODE in CMake).

A text that the run without MPI must print (e.g. with "-v 99", to check that a
fast algorithm is used and not its fallback, which gives the same results) is
given with --expect.
"""

import argparse
import json
import math
import os
import re
import shlex
import shutil
import struct
import subprocess
import sys
import tempfile
import time
import zlib


SKIPPED = 77  # the exit code of a skipped test


def _split_options(s):
    """Split a shell-style options string into a list of arguments.

    Uses POSIX-style splitting on all platforms so quoting and escaping
    behave the same everywhere. Paths containing backslashes should be
    written with forward slashes or with escaped backslashes if they appear
    inside an option string; in the typical CMake usage, paths are passed
    via ``--workdir'' and the option strings only carry relative filenames
    plus flags, so this rarely matters.
    """
    return shlex.split(s) if s else []


def _format_cmd(cmd):
    """Return a shell-quoted representation of cmd for human-readable logging."""
    return ' '.join(shlex.quote(c) for c in cmd)


def _sanitize_name(name):
    """Return ``name'' reduced to characters safe in a directory name."""
    cleaned = re.sub(r'[^A-Za-z0-9._-]+', '_', name or '').strip('_')
    return cleaned or 'test'


def setup_temp_workdir(source_workdir, extra_files, name):
    """Create a fresh temp tree containing the tutorial's .geo/.pro files.

    All top-level .geo and .pro files of ``source_workdir'' are copied into
    a directory inside the temp tree whose basename matches
    ``source_workdir'' -- so relative paths like ``../Lib.pro'' (used by the
    bonus tutorial) resolve to the same place as in the source tree, once
    the relevant parent file is brought in via ``extra_files''.

    Each entry in ``extra_files'' is a path relative to ``source_workdir''
    (e.g. ``../shared.pro''); its target inside the temp tree is computed
    by applying the same relative path to the temp run dir.

    Returns ``(temp_root, run_dir)'': ``temp_root'' is the outermost
    temporary directory to remove later, and ``run_dir'' is the cwd to
    pass to gmsh/getdp.
    """
    source_workdir = os.path.abspath(source_workdir)
    basename = os.path.basename(source_workdir.rstrip(os.sep)) or 'work'
    prefix = 'getdp_{}_'.format(_sanitize_name(name))
    temp_root = tempfile.mkdtemp(prefix=prefix)
    run_dir = os.path.join(temp_root, basename)
    os.makedirs(run_dir)

    # Copy top-level .geo / .pro files from the source workdir.
    for entry in sorted(os.listdir(source_workdir)):
        src = os.path.join(source_workdir, entry)
        if os.path.isfile(src) and entry.lower().endswith(('.geo', '.pro')):
            shutil.copy2(src, os.path.join(run_dir, entry))

    # Copy each extra file, preserving its position relative to run_dir so
    # that relative includes like ``../Lib.pro'' still resolve.
    for rel in extra_files:
        # Source path: resolve ``rel'' against the original source_workdir.
        src = os.path.normpath(os.path.join(source_workdir, rel))
        if not os.path.exists(src):
            raise FileNotFoundError(
                'extra file not found: {!r} (resolved to {})'.format(rel, src))
        # Destination: the same relative path under the temp run_dir, then
        # check that the result stays inside temp_root (defense-in-depth
        # against an extra-file path like ``../../../etc/passwd'').
        dst = os.path.normpath(os.path.join(run_dir, rel))
        try:
            common = os.path.commonpath([os.path.abspath(dst), temp_root])
        except ValueError:  # different drives on Windows
            common = ''
        if common != temp_root:
            raise ValueError(
                'extra file path {!r} resolves outside the temp tree'
                .format(rel))
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        if os.path.isdir(src):
            shutil.copytree(src, dst)
        else:
            shutil.copy2(src, dst)

    return temp_root, run_dir


_NUMBER = re.compile(r'[-+]?(?:\d+\.?\d*|\.\d+)(?:[eE][-+]?\d+)?')


def read_numbers(path):
    """Return the numbers of a text file, as one list for each of its lines
    that has numbers (comment lines, which start with #, apart), or None if
    the file is binary or has a NaN or an Inf.

    The values of a mesh-based Gmsh view ($ElementNodeData sections) are
    returned as one list for each element, sorted by view, time step and
    element, without the mesh: in parallel each rank writes the section of its
    own elements, so they do not come in the order of the sequential file.
    """
    with open(path, 'rb') as f:
        raw = f.read()
    if b'\0' in raw:
        return None
    text = raw.decode('utf-8', errors='replace').replace('\r', '')
    # (the precise search is slow on large files: only if the letters are
    # there)
    low = raw.lower()
    if (b'nan' in low or b'inf' in low) and \
       re.search(r'(?<![\w.])[-+]?(nan|inf)(?![\w.])', text, re.IGNORECASE):
        return None
    lines = text.split('\n')
    if '$ElementNodeData' not in lines:
        # (not the comments: the header of a Gnuplot file has the version of
        # GetDP, with its git hash)
        rows = [[float(x) for x in _NUMBER.findall(line)] for line in lines
                if not line.startswith('#')]
        return [row for row in rows if row]
    values = {}
    i = 0
    while i < len(lines):
        if lines[i] != '$ElementNodeData':
            i += 1
            continue
        nb_strings = int(lines[i + 1])
        view = lines[i + 2] if nb_strings else ''
        i += 2 + nb_strings
        i += 1 + int(lines[i])  # real tags (the time)
        nb_tags = int(lines[i])
        tags = [int(x) for x in lines[i + 1:i + 1 + nb_tags]]
        i += 1 + nb_tags
        step, nb_comp = tags[0], tags[1]
        # MSH 4.2: the number of blocks, then for each block the type and the
        # number of values of its elements, their number, their tags and then
        # their values
        nb_blocks = int(lines[i].split()[0])
        i += 1
        for _ in range(nb_blocks):
            words = lines[i].split()
            mult, n = int(words[1]), int(words[2])
            tags = [int(x) for x in lines[i + 1:i + 1 + n]]
            for tag, line in zip(tags, lines[i + 1 + n:i + 1 + 2 * n]):
                key = (view, step, tag)
                if key in values:  # an element written twice (by two ranks)
                    return None
                row = [float(x) for x in line.split()]
                if len(row) != mult * nb_comp:
                    return None
                values[key] = row
            i += 1 + 2 * n
    return [values[key] for key in sorted(values)]


_numbers = {}


def numbers_of(path):
    """read_numbers(path), read once (the results of the run without MPI are
    compared with the reference and with each parallel run)."""
    if path not in _numbers:
        _numbers[path] = read_numbers(path)
    return _numbers[path]


def is_binary(path):
    with open(path, 'rb') as f:
        return b'\0' in f.read()


def result_files(directory):
    """Return the result files of a run directory (.txt, .dat, .pos, .vtu),
    relative to it, sorted."""
    paths = []
    for root, _, files in os.walk(directory):
        for name in files:
            if name.lower().endswith(('.txt', '.dat', '.pos', '.vtu')):
                path = os.path.relpath(os.path.join(root, name), directory)
                paths.append(path.replace(os.sep, '/'))
    return sorted(paths)


def largest_value(columns):
    """Return the largest number of a file, given the smallest value, the
    largest value and whether all the values are integers for each of its
    columns. The columns of integers (region, element and node numbers, which
    are not on the scale of the results) only count for 1e-6 times their
    largest number."""
    largest = 1e-300
    for smallest, biggest, integers in columns:
        m = max(abs(smallest), abs(biggest))
        largest = max(largest, 1e-6 * m if integers else m)
    return largest


def compare_numbers(a, b):
    """Return the largest relative difference between two lists of lines of
    numbers, or None if they do not have the same numbers of numbers.

    A file mixes numbers of different sizes (the coordinates of a point and
    the value of a small field at this point, for example). The numbers are
    thus compared column by column: a difference is relative to the largest
    number of the reference at the same position in the lines of the same
    length. A column of numbers that are all negligible in both files (at
    most 1e-6 times the largest number of the reference, see largest_value:
    rounding errors around zero, e.g. the imaginary parts of real
    eigenvalues) is not compared; if it is negligible in one file only, it is
    compared with this threshold.
    """
    if [len(row) for row in a] != [len(row) for row in b]:
        return None
    # the lines of each length, as columns
    lengths = sorted(set(len(row) for row in a))
    noise = 1e-6 * largest_value(
        [(min(x), max(x), all(float(v).is_integer() for v in x))
         for n in lengths for x in zip(*[row for row in a if len(row) == n])])
    diff = 0.
    for n in lengths:
        columns_a = zip(*[row for row in a if len(row) == n])
        columns_b = zip(*[row for row in b if len(row) == n])
        for x, y in zip(columns_a, columns_b):
            if max(map(abs, x)) <= noise and max(map(abs, y)) <= noise:
                continue
            scale = max(max(map(abs, x)), noise)
            diff = max(diff, max(map(abs, map(float.__sub__, x, y))) / scale)
    return diff


def compare_dirs(reference, other, tolerance, ignored=()):
    """Compare the numbers of the text result files of two run directories,
    except the files whose name is in ``ignored''.

    Returns 1 if a file is missing or differs by more than ``tolerance'' (see
    compare_numbers), and 0 otherwise.
    """
    nb_files = nb_failed = 0
    for rel in result_files(reference):
        ref = os.path.join(reference, rel)
        if os.path.basename(rel) in ignored:
            print('[compare] {}: ignored'.format(rel))
            continue
        if is_binary(ref):
            print('[compare] {}: binary file, skipped'.format(rel))
            continue
        nb_files += 1
        if not os.path.exists(os.path.join(other, rel)):
            print('[compare] {}: FAILED, missing'.format(rel))
            nb_failed += 1
            continue
        a = numbers_of(ref)
        b = read_numbers(os.path.join(other, rel))
        if a is None or b is None:
            print('[compare] {}: FAILED, NaN, Inf or unreadable values'
                  .format(rel))
            nb_failed += 1
            continue
        diff = compare_numbers(a, b)
        if diff is None:
            print('[compare] {}: FAILED, not the same numbers of values'
                  .format(rel))
            nb_failed += 1
            continue
        ok = diff <= tolerance
        print('[compare] {}: {} lines, max relative difference {:.1e}{}'
              .format(rel, len(a), diff, '' if ok else ' FAILED'))
        if not ok:
            nb_failed += 1
    if not nb_files:
        print('[compare] FAILED, no result file to compare')
        nb_failed = 1
    sys.stdout.flush()
    return 1 if nb_failed else 0


def mesh_sizes(path):
    """Return the numbers of nodes and of elements of a .msh file (MSH 4 or
    2, text or binary) and a checksum of its elements (their tags and those
    of their nodes: meshes with the same nodes can differ), or None if they
    cannot be read. The coordinates of the nodes are left out: they can
    differ by rounding errors from one machine to another."""
    with open(path, 'rb') as f:
        raw = f.read()
    m = re.match(rb'\$MeshFormat\s+(\d+)[\d.]*[ \t]+(\d+)', raw)
    if not m:
        return None
    version, binary = int(m.group(1)), m.group(2) == b'1'
    sizes = []
    for section in (b'$Nodes', b'$Elements'):
        i = raw.find(b'\n' + section + b'\n')
        if i < 0:
            return None
        i += len(section) + 2
        try:
            if version >= 4 and binary:
                # the number of entity blocks, then the number
                sizes.append(struct.unpack_from('<Q', raw, i + 8)[0])
            else:
                words = raw[i:raw.index(b'\n', i)].split()
                sizes.append(int(words[1 if version >= 4 else 0]))
        except (ValueError, IndexError, struct.error):
            return None
    end = raw.rfind(b'$EndElements')
    if end < i:
        return None
    return sizes + [zlib.crc32(raw[i:end])]


def mesh_fingerprint(run_dir):
    """Return the numbers of nodes and elements and the checksum of the
    elements of each mesh file of a run directory (see mesh_sizes): what
    tells if results were computed on the same meshes."""
    meshes = {}
    for root, _, files in os.walk(run_dir):
        for name in files:
            if name.lower().endswith('.msh'):
                path = os.path.join(root, name)
                rel = os.path.relpath(path, run_dir).replace(os.sep, '/')
                meshes[rel] = mesh_sizes(path)
    return meshes


def summarize(rows):
    """Return the summary of the numbers of a file (see read_numbers): for
    the lines of each length, their number and the sum, the sum of the
    absolute values, the smallest and the largest value of each column."""
    groups = {}
    for n in sorted(set(len(row) for row in rows)):
        columns = list(zip(*[row for row in rows if len(row) == n]))
        groups[str(n)] = {
            'lines': len(columns[0]),
            'columns': [[math.fsum(c), math.fsum(map(abs, c)), min(c), max(c)]
                        for c in columns]}
    return groups


def compare_summaries(new, ref, same_mesh):
    """Return the largest relative difference between two summaries of a
    file and the number of values compared, or None if they do not have the
    same numbers of values.

    On another mesh only the lines whose number is the same are compared.
    As in compare_numbers the differences are relative to the largest number
    of the column in the reference, or to 1e-6 times the largest number of the
    file if the column is negligible (and a column negligible in both is not
    compared); those of the sums are per line.
    """
    def same(k):
        return (k in new and new[k]['lines'] == ref[k]['lines'] and
                len(new[k]['columns']) == len(ref[k]['columns']))
    keys = [k for k in sorted(ref) if same(k)]
    if same_mesh and (set(new) != set(ref) or len(keys) != len(ref)):
        return None
    noise = 1e-6 * largest_value(
        [(c[2], c[3], all(float(v).is_integer() for v in c))
         for g in ref.values() for c in g['columns']])
    diff, nb = 0., 0
    for k in keys:
        n = ref[k]['lines']
        nb += n * len(ref[k]['columns'])
        for x, y in zip(new[k]['columns'], ref[k]['columns']):
            if max(abs(x[2]), abs(x[3]), abs(y[2]), abs(y[3])) <= noise:
                continue
            scale = max(abs(y[2]), abs(y[3]), noise)
            diff = max(diff, abs(x[0] - y[0]) / (n * scale),
                       abs(x[1] - y[1]) / (n * scale),
                       abs(x[2] - y[2]) / scale, abs(x[3] - y[3]) / scale)
    return diff, nb


def view_times(path):
    """Return the summary (see summarize) of the time values of the sections
    of a mesh-based Gmsh view, which read_numbers leaves out, or None if the
    file is not such a view."""
    with open(path, errors='replace') as f:
        lines = f.read().split('\n')
    # (after the number of string tags, these tags and the number of real tags)
    times = [[float(lines[i + 3 + int(lines[i + 1])])]
             for i, line in enumerate(lines) if line == '$ElementNodeData']
    return summarize(times)['1'] if times else None


def write_reference(path, reference):
    """Write a reference file, with the 4 numbers of a column on a line."""
    text = json.dumps(reference, indent=1, sort_keys=True)
    text = re.sub(r'\[\s+([^\[\]{}]*?)\s+\]',
                  lambda m: '[' + ' '.join(m.group(1).split()) + ']', text)
    os.makedirs(os.path.dirname(os.path.abspath(path)), exist_ok=True)
    # (the tests <name> and <name>_mpi can write the same file at the same
    # time)
    tmp = '{}.{}.tmp'.format(path, os.getpid())
    with open(tmp, 'w') as f:
        f.write(text + '\n')
    os.replace(tmp, path)


def check_reference(path, run_dir, meshes, gmsh, ignored, tolerance,
                    loose_tolerance, update):
    """Compare the summary of the text result files of a run directory with
    the reference stored in ``path'' (see the top of the file), or write this
    reference if ``update''. ``meshes'' is the mesh_fingerprint of the run.

    Returns 1 if there is no reference, if a file is missing, new or has a
    NaN, or if its values differ by more than the tolerance, and 0 otherwise.
    """
    files, binary = {}, []
    for rel in result_files(run_dir):
        if os.path.basename(rel) in ignored:
            continue
        full = os.path.join(run_dir, rel)
        if is_binary(full):
            binary.append(rel)
            continue
        rows = numbers_of(full)
        files[rel] = None if rows is None else summarize(rows)
        times = view_times(full)
        if rows is not None and times:
            files[rel]['times'] = times
    nb_failed = 0

    if update:
        for rel in sorted(files):
            if files[rel] is None:
                print('[reference] {}: FAILED, NaN, Inf or unreadable values'
                      .format(rel))
                nb_failed += 1
        if binary:
            print('[reference] FAILED, binary result files: {}'
                  .format(', '.join(binary)))
            nb_failed += 1
        if not nb_failed:
            version = ''
            try:
                p = subprocess.run([gmsh, '--version'], capture_output=True,
                                   text=True, stdin=subprocess.DEVNULL)
                version = (p.stdout + p.stderr).strip().split('\n')[-1]
            except OSError:
                pass
            write_reference(path, {'gmsh': version, 'meshes': meshes,
                                   'files': files})
            print('[reference] written: {} ({} files)'
                  .format(path, len(files)))
        sys.stdout.flush()
        return 1 if nb_failed else 0

    try:
        with open(path) as f:
            ref = json.load(f)
    except (OSError, ValueError) as exc:
        print('[reference] FAILED, no reference ({}): check the results, then '
              'write it with GETDP_TEST_UPDATE=1 (see tests/README.md)'
              .format(exc), flush=True)
        return 1
    same_mesh = (meshes == ref['meshes'])
    if same_mesh:
        tol = tolerance
    else:
        tol = loose_tolerance
        def sizes(m):
            return ', '.join('{} {}'.format(k, (m[k] or ['?'] * 2)[:2])
                             for k in sorted(m))
        print('[reference] not the meshes of the reference (nodes and '
              'elements: {}; reference, made with Gmsh {}: {}): only the '
              'values whose number does not follow the mesh are compared, {}'
              .format(sizes(meshes), ref.get('gmsh', '?'),
                      sizes(ref['meshes']),
                      'for information' if tol is None else
                      'with tolerance {:g}'.format(tol)))
    for rel in sorted(set(files) | set(ref['files'])):
        if rel in binary:
            print('[reference] {}: binary file, skipped'.format(rel))
            continue
        if rel not in files:
            print('[reference] {}: FAILED, missing'.format(rel))
            nb_failed += 1
            continue
        if rel not in ref['files']:
            print('[reference] {}: FAILED, not in the reference'.format(rel))
            nb_failed += 1
            continue
        if files[rel] is None:
            print('[reference] {}: FAILED, NaN, Inf or unreadable values'
                  .format(rel))
            nb_failed += 1
            continue
        if ref['files'][rel] is None:
            result = None
        else:
            if 'times' not in ref['files'][rel]:  # an older reference
                files[rel].pop('times', None)
            result = compare_summaries(files[rel], ref['files'][rel],
                                       same_mesh)
        if result is None:
            print('[reference] {}: FAILED, not the same numbers of values'
                  .format(rel))
            nb_failed += 1
            continue
        diff, nb = result
        if not nb:
            print('[reference] {}: not compared'.format(rel))
            continue
        ok = tol is None or diff <= tol
        print('[reference] {}: {} values, max relative difference {:.1e}{}'
              .format(rel, nb, diff, '' if ok else ' FAILED'))
        if not ok:
            nb_failed += 1
    if nb_failed:
        print('[reference] reference: {} (if the change of the results is '
              'meant, write it with GETDP_TEST_UPDATE=1)'.format(path))
    sys.stdout.flush()
    return 1 if nb_failed else 0


def test_environment():
    """Environment of the commands of a test: one thread per process, as ctest
    runs several tests at the same time, some of them on several ranks. (A
    threaded BLAS, e.g. the OpenBLAS of Debian that PETSc and MUMPS use,
    otherwise starts as many threads as cores in each process, which wait
    actively: the tests then take tens of times longer.)"""
    env = dict(os.environ)
    env.setdefault('OMP_NUM_THREADS', '1')
    env.setdefault('OPENBLAS_NUM_THREADS', '1')
    return env


def mpi_environment():
    """Environment for mpiexec in a test: Open MPI refuses by default to run
    as root (as in a Docker container) or with more ranks than cores."""
    env = test_environment()
    env.setdefault('OMPI_ALLOW_RUN_AS_ROOT', '1')
    env.setdefault('OMPI_ALLOW_RUN_AS_ROOT_CONFIRM', '1')
    env.setdefault('OMPI_MCA_rmaps_base_oversubscribe', 'true')  # Open MPI 4
    env.setdefault('PRTE_MCA_rmaps_default_mapping_policy',
                   ':oversubscribe')  # Open MPI 5
    return env


def getdp_info(getdp):
    """The output of "getdp -info", or None if it does not complete.

    The output goes to a file rather than a pipe, and is cached next to
    the executable (for as long as the executable is unchanged), so that
    the tests of a run call "getdp -info" only once: on Windows, under
    Cygwin, it was seen to hang once in a while, for several tests in a
    row, which then took the whole test timeout.
    """
    exe = getdp if os.path.isfile(getdp) else shutil.which(getdp)
    cache, key = None, None
    if exe:
        st = os.stat(exe)
        key = '{} {}'.format(st.st_size, st.st_mtime_ns)
        cache = os.path.join(os.path.dirname(os.path.abspath(exe)),
                             '.getdp-info.txt')
        try:
            with open(cache) as f:
                if f.readline().rstrip('\n') == key:
                    return f.read()
        except OSError:
            pass
    fd, path = tempfile.mkstemp(prefix='getdp-info-', suffix='.txt',
                                dir=os.path.dirname(cache) if cache else None)
    os.close(fd)
    try:
        info = None
        for attempt in range(3):
            with open(path, 'w') as f:
                try:
                    subprocess.run([getdp, '-info'], check=False,
                                   stdin=subprocess.DEVNULL, stdout=f,
                                   stderr=subprocess.STDOUT, timeout=60)
                except subprocess.TimeoutExpired:
                    print('[requires] getdp -info timed out (attempt {})'
                          .format(attempt + 1), flush=True)
                    continue
                except OSError as exc:
                    print('[requires] ERROR running getdp -info: {}'.format(
                        exc), flush=True)
                    break
            with open(path) as f:
                info = f.read()
            break
        if info is not None and cache:
            # (written whole and renamed, since tests run concurrently)
            with open(path, 'w') as f:
                f.write(key + '\n' + info)
            try:
                os.replace(path, cache)
            except OSError:
                pass  # (e.g. the cache open in another test, on Windows)
        return info
    finally:
        if os.path.exists(path):
            os.remove(path)


def run_step(label, executable, args, workdir, env=None, output=None):
    """Run one external command (gmsh or getdp). Returns its exit code.

    stdout and stderr are inherited from the parent, so output appears
    directly in the CTest log. A clearly formatted header makes the log
    easy to scan when several tests run back-to-back. With a list output, they
    are added to it instead, and printed without the debug messages.
    """
    cmd = [executable] + args
    print('-' * 70, flush=True)
    print('[{}] cwd: {}'.format(label, workdir), flush=True)
    print('[{}] cmd: {}'.format(label, _format_cmd(cmd)), flush=True)
    start = time.monotonic()
    try:
        # (no standard input: a program that prompts, e.g. Arpack for its
        # parameters, gets end-of-file instead of waiting)
        proc = subprocess.run(cmd, cwd=workdir, check=False, env=env,
                              stdin=subprocess.DEVNULL,
                              stdout=None if output is None
                              else subprocess.PIPE,
                              stderr=None if output is None
                              else subprocess.STDOUT)
        rc = proc.returncode
        if output is not None:
            text = proc.stdout.decode('utf-8', 'replace').replace('\r', '\n')
            output.append(text)
            print('\n'.join(l for l in text.splitlines()
                            if not l.lstrip().startswith('Debug')),
                  flush=True)
    except FileNotFoundError:
        print('[{}] ERROR: executable not found: {}'.format(
            label, executable), flush=True)
        return 127
    except OSError as exc:
        print('[{}] ERROR: {}'.format(label, exc), flush=True)
        return 1
    elapsed = time.monotonic() - start
    status = 'OK' if rc == 0 else 'FAILED (exit {})'.format(rc)
    print('[{}] {} in {:.2f}s'.format(label, status, elapsed), flush=True)
    return rc


def main(argv=None):
    parser = argparse.ArgumentParser(
        description='Run a GetDP test (gmsh + getdp), see tests/README.md.',
        formatter_class=argparse.RawDescriptionHelpFormatter,
        epilog='Returns 0 if every requested step succeeds, or the failing '
               'step\'s exit code otherwise.')
    parser.add_argument(
        '--gmsh', required=True, metavar='PATH',
        help='Path to the gmsh executable (typically found by CMake).')
    parser.add_argument(
        '--getdp', required=True, metavar='PATH',
        help='Path to the getdp executable (typically found by CMake).')
    parser.add_argument(
        '--workdir', metavar='DIR', default=None,
        help='Directory in which gmsh and getdp are run '
             '(default: current directory).')
    parser.add_argument(
        '--name', metavar='NAME', default='',
        help='Human-readable test name shown in log output.')
    parser.add_argument(
        '--gmsh-options', metavar='STRING', action='append', default=[],
        help='Shell-style string of arguments for gmsh, split exactly as a '
             'shell would (e.g. "microstrip.geo -2"). Empty (the default) '
             'skips the gmsh step. Several gmsh commands, run one after the '
             'other, are given by repeating the option (or separated by '
             '" ; ").')
    parser.add_argument(
        '--getdp-options', metavar='STRING', action='append', default=[],
        help='Shell-style string of arguments for getdp (e.g. '
             '"microstrip.pro -solve Ele -pos Map"). Empty (the default) '
             'skips the getdp step. Several getdp commands, run one after '
             'the other, are given by repeating the option (or separated by '
             '" ; ").')
    parser.add_argument(
        '--extra-files', metavar='PATH', action='append', default=[],
        help='Extra file or directory to copy into the temp working tree '
             '(in addition to the .geo/.pro files in --workdir). PATH is '
             'interpreted relative to --workdir and copied to the same '
             'position relative to the temp run directory, so includes like '
             '"../Lib.pro" resolve correctly. May be given multiple times.')
    parser.add_argument(
        '--mpiexec', metavar='PATH', default='',
        help='Path to mpiexec: with --ranks, also run getdp in parallel and '
             'compare its results with those of the run without MPI.')
    parser.add_argument(
        '--ranks', metavar='LIST', default='',
        help='Comma-separated numbers of MPI ranks of the parallel runs '
             '(e.g. "2,3").')
    parser.add_argument(
        '--tolerance', metavar='VALUE', type=float, default=1e-5,
        help='Largest accepted relative difference between a parallel and '
             'the sequential run, column by column in each file '
             '(default: 1e-5).')
    parser.add_argument(
        '--ignore', metavar='FILE', action='append', default=[],
        help='Name of a result file that is not compared, with the parallel '
             'runs or with the reference (a result that is not unique, for '
             'example). May be given multiple times.')
    parser.add_argument(
        '--binary', action='store_true',
        help='The run without MPI writes binary files ("-bin" is added to '
             'the getdp commands), unless the test also runs in parallel or '
             'writes its reference.')
    parser.add_argument(
        '--reference', metavar='FILE', default='',
        help='JSON file with the reference summary of the results of the '
             'run without MPI, which is compared with it.')
    parser.add_argument(
        '--update', action='store_true',
        help='Write the file of --reference instead of comparing with it '
             '(also with the environment variable GETDP_TEST_UPDATE).')
    parser.add_argument(
        '--reference-tolerance', metavar='VALUE', type=float, default=1e-6,
        help='Largest accepted relative difference with the reference, on '
             'the meshes of the reference (default: 1e-6).')
    parser.add_argument(
        '--loose-tolerance', metavar='VALUE', type=float, default=None,
        help='Largest accepted relative difference with the reference on '
             'other meshes than those of the reference (default: none, the '
             'differences are only printed).')
    parser.add_argument(
        '--requires', metavar='TEXT', action='append', default=[],
        help='Text that "getdp -info" must print for the test to run (e.g. '
             '"real arithmetic"); the test is otherwise skipped (exit code '
             '77). May be given multiple times.')
    parser.add_argument(
        '--expect', metavar='TEXT', action='append', default=[],
        help='Text that the getdp commands must print in the run without MPI '
             '(all of them together). May be given multiple times.')
    args = parser.parse_args(argv)
    ranks = [int(n) for n in args.ranks.split(',') if n.strip()]
    update = bool(args.reference) and (
        args.update or
        os.environ.get('GETDP_TEST_UPDATE', '0') not in ('', '0'))
    if ranks and not args.mpiexec:
        sys.stderr.write('ERROR: --ranks needs --mpiexec\n')
        return 2

    source_workdir = args.workdir or os.getcwd()
    if not os.path.isdir(source_workdir):
        sys.stderr.write(
            'ERROR: --workdir does not exist: {}\n'.format(source_workdir))
        return 2

    # the arguments of each gmsh and getdp command (separated by ";")
    def commands(options):
        cmds = []
        for option in options:
            cmds.append([])
            for word in _split_options(option):
                if word == ';':
                    cmds.append([])
                else:
                    cmds[-1].append(word)
        return [c for c in cmds if c]
    gmsh_commands = commands(args.gmsh_options)
    getdp_commands = commands(args.getdp_options)
    gmsh_args = gmsh_commands[0] if gmsh_commands else []
    getdp_args = getdp_commands[0] if getdp_commands else []
    if not gmsh_args and not getdp_args:
        sys.stderr.write(
            'ERROR: at least one of --gmsh-options or --getdp-options '
            'must be non-empty\n')
        return 2

    label = args.name or 'test'
    print('=== {} ==='.format(label), flush=True)

    if args.requires:
        info = getdp_info(args.getdp)
        if info is None:
            sys.stderr.write('ERROR: getdp -info did not complete\n')
            return 2
        missing = [r for r in args.requires if r not in info]
        if missing:
            print('=== {} SKIPPED: getdp -info does not print {} ==='.format(
                label, ', '.join(repr(r) for r in missing)), flush=True)
            return SKIPPED
    overall_start = time.monotonic()

    # Copy sources into a fresh temp directory so concurrent tests on the
    # same tutorial don't collide on .msh/.pos/.txt/.res output files.
    try:
        temp_root, run_dir = setup_temp_workdir(
            source_workdir, args.extra_files, label)
    except (FileNotFoundError, ValueError, OSError) as exc:
        sys.stderr.write('ERROR setting up temp workdir: {}\n'.format(exc))
        return 2
    print('[setup] temp run dir: {}'.format(run_dir), flush=True)

    rc = 0
    failing_step = None
    try:
        for c in gmsh_commands:
            rc = run_step('gmsh', args.gmsh, c, run_dir,
                          test_environment())
            if rc != 0:
                failing_step = 'gmsh'
                break

        meshes = mesh_fingerprint(run_dir) if rc == 0 else {}

        # The parallel runs start from a copy of the meshed run directory,
        # next to it in the temp tree (so that ``..'' includes still resolve).
        parallel_dirs = []
        if rc == 0 and getdp_args:
            for n in ranks:
                copy = os.path.join(temp_root, 'mpi{}'.format(n))
                shutil.copytree(temp_root, copy,
                                ignore=shutil.ignore_patterns('mpi[0-9]*'))
                parallel_dirs.append(
                    (n, os.path.join(copy, os.path.basename(run_dir))))

        output = []
        for command in getdp_commands:
            if rc != 0:
                break
            if args.binary and not ranks and not update:
                command = command + ['-bin']
            rc = run_step('getdp', args.getdp, command, run_dir,
                          test_environment(),
                          output if args.expect else None)
            if rc != 0:
                failing_step = 'getdp'

        if rc == 0:
            for text in args.expect:
                if not any(text in o for o in output):
                    print('[expect] not printed by getdp: {}'.format(text),
                          flush=True)
                    rc = 1
                    failing_step = 'expected output'

        if rc == 0 and args.reference:
            rc = check_reference(args.reference, run_dir, meshes, args.gmsh,
                                 args.ignore, args.reference_tolerance,
                                 args.loose_tolerance, update)
            if rc != 0:
                failing_step = 'comparison with the reference'

        for n, parallel_dir in parallel_dirs:
            if rc != 0:
                break
            step = 'getdp on {} ranks'.format(n)
            for command in getdp_commands:
                if rc != 0:
                    break
                rc = run_step(step, args.mpiexec,
                              ['-n', str(n), args.getdp] + command,
                              parallel_dir, mpi_environment())
            if rc == 0:
                step = ('comparison of {} ranks with the run without MPI'
                        .format(n))
                rc = compare_dirs(run_dir, parallel_dir, args.tolerance,
                                  args.ignore)
            if rc != 0:
                failing_step = step
    finally:
        if rc == 0:
            shutil.rmtree(temp_root, ignore_errors=True)
        else:
            # Keep the temp tree on failure so the .msh/.pos/log files are
            # available for inspection. CTest captures this line in the log.
            print('[cleanup] kept temp dir for inspection: {}'
                  .format(temp_root), flush=True)

    if rc != 0:
        print('=== {} FAILED at {} step ==='.format(label, failing_step),
              flush=True)
        return 1  # (an exit code that is a multiple of 256 would read as 0)

    elapsed = time.monotonic() - overall_start
    print('=== {} PASSED in {:.2f}s ==='.format(label, elapsed), flush=True)
    return 0


if __name__ == '__main__':
    sys.exit(main())
