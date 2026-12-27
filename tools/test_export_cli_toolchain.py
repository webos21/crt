"""Native-provider target/argv fixtures, not consumer runtime acceptance."""
import json
import tempfile
import unittest
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_cli_toolchain as exporter
import crt_full_toolchain as full


class NativePolicy(unittest.TestCase):
    def test_only_explicit_native_pairs_are_supported(self):
        self.assertEqual({'os': 'linux', 'arch': 'x86_64'}, exporter.native_target('Linux', 'x86_64'))
        self.assertEqual({'os': 'linux', 'arch': 'aarch64'}, exporter.native_target('Linux', 'aarch64'))
        self.assertEqual({'os': 'macos', 'arch': 'aarch64'}, exporter.native_target('Darwin', 'arm64'))
        self.assertEqual({'os': 'windows', 'arch': 'x86_64'}, exporter.native_target('Windows', 'AMD64'))
        self.assertEqual({'os': 'windows', 'arch': 'aarch64'}, exporter.native_target('Windows', 'ARM64'))
        for system, arch in [('Darwin', 'x86_64'), ('Linux', 'riscv64'), ('Windows', 'x86')]:
            with self.subTest(system=system, arch=arch), self.assertRaises(ValueError):
                exporter.native_target(system, arch)

    def test_sdk_paths_spaces_and_link_order_remain_typed_arguments(self):
        sdk = Path('/handoff/SDK space 한글/dev')
        resource = '/compiler/resource'
        captured = ['-isystem' + str(sdk) + '/include', '-isystem' + resource + '/include',
                    '-Wl,-force_symbols_not_weak_list,' + str(sdk) + '/lib/libc++.notweak.exp',
                    str(sdk) + '/lib/libc++.a', '@OBJECTS@', '@LIBRARIES@', '@SOURCE@.cpp', '-o', '@OUTPUT@']
        self.assertEqual(['-isystem@SDK@/include', '-isystem@RESOURCE@/include',
                          '-Wl,-force_symbols_not_weak_list,@SDK@/lib/libc++.notweak.exp',
                          '@SDK@/lib/libc++.a', '@OBJECTS@', '@LIBRARIES@', '@SOURCE@', '-o', '@OUTPUT@'],
                         exporter.normalize_argv(captured, sdk, resource, 'cpp'))

    def test_windows_spellings_of_the_sdk_and_resource_directory_are_normalized(self):
        sdk = Path('C:/Users/Lee/SDK space 한글/dev')
        captured = ['--sysroot=C:/Users/Lee/SDK space 한글/dev', '-I' + r'C:\Program Files\LLVM\lib\clang\22' + r'\include',
                    'C:/Users/Lee/SDK space 한글/dev/lib/libc.a']
        self.assertEqual(['--sysroot=@SDK@', '-I@RESOURCE@/include', '@SDK@/lib/libc.a'],
                         [value.replace(r'@RESOURCE@\include', '@RESOURCE@/include') for value in
                          exporter.normalize_argv(captured, sdk, r'C:\Program Files\LLVM\lib\clang\22', 'cpp')])

    def test_portable_contract_replaces_the_os_sdk_location_and_keeps_no_machine_path(self):
        location = '/Applications/Xcode.app/SDKs/MacOSX.sdk'
        result = {'target': {'os': 'macos', 'arch': 'aarch64'}, 'external_os_sdk': location,
                  'commands': {'compile_c': ['-isysroot', location, '@SOURCE@']},
                  'modes': {'executable-static': {'compile_c': ['-isysroot', location, '-c'], 'archive': ['rcs']}}}
        exporter.make_portable(result)
        self.assertNotIn('external_os_sdk', result)
        self.assertEqual({'kind': 'macos-xcode-sdk'}, result['os_sdk'])
        self.assertEqual(['-isysroot', '@OS_SDK@', '@SOURCE@'], result['commands']['compile_c'])
        self.assertEqual(['-isysroot', '@OS_SDK@', '-c'], result['modes']['executable-static']['compile_c'])
        self.assertNotIn(location, str(result))

    def test_portable_windows_contract_handles_both_path_spellings(self):
        location = 'C:/Program Files (x86)/Windows Kits/10/Lib/10.0.26100.0/um/x64'
        result = {'target': {'os': 'windows', 'arch': 'x86_64'}, 'external_os_sdk': location, 'commands': {},
                  'modes': {'executable-static': {'link_c': ['-Wl,/libpath:' + location, '-Wl,/libpath:' + location.replace('/', '\\')]}}}
        exporter.make_portable(result)
        self.assertEqual({'kind': 'windows-um-import-libraries'}, result['os_sdk'])
        self.assertEqual(['-Wl,/libpath:@OS_SDK@'] * 2, result['modes']['executable-static']['link_c'])

    def test_a_linux_contract_has_no_os_sdk_and_is_unchanged(self):
        result = {'target': {'os': 'linux', 'arch': 'x86_64'}, 'commands': {'a': ['x']}, 'modes': {}}
        before = str(result)
        self.assertEqual(before, str(exporter.make_portable(result)))

    def test_linux_shared_executables_find_a_project_library_beside_them(self):
        link = ['-nostdlib', '-Wl,-rpath,@SDK@/lib', '@OBJECTS@', '@LIBRARIES@', '-o', '@OUTPUT@']
        fixed = exporter.project_local_shared_rpath(link, 'executable-shared', 'link', 'linux')
        self.assertEqual(['-nostdlib', '-Wl,-rpath,@SDK@/lib', '-Wl,-rpath,$ORIGIN', '@OBJECTS@', '@LIBRARIES@',
                          '-o', '@OUTPUT@'], fixed)
        # idempotent, and the C vector that has no rpath at all gets the entry too
        self.assertEqual(fixed, exporter.project_local_shared_rpath(fixed, 'executable-shared', 'link', 'linux'))
        self.assertIn('-Wl,-rpath,$ORIGIN', exporter.project_local_shared_rpath(
            ['@OBJECTS@', '@LIBRARIES@'], 'executable-shared', 'link', 'linux'))

    def test_other_modes_operations_and_hosts_are_unchanged(self):
        link = ['-Wl,-rpath,@SDK@/lib', '@OBJECTS@', '@LIBRARIES@']
        for mode, operation, target_os in [('executable-static', 'link', 'linux'), ('static-library', 'link', 'linux'),
                                           ('shared-library', 'link', 'linux'), ('executable-shared', 'compile', 'linux'),
                                           ('executable-shared', 'link', 'macos')]:
            with self.subTest(mode=mode, operation=operation, target_os=target_os):
                self.assertEqual(link, exporter.project_local_shared_rpath(link, mode, operation, target_os))

    def test_wrapper_temporary_files_are_not_replayable(self):
        sdk = Path('/handoff/SDK/dev')
        stale = ['-Wl,--no-as-needed', '/tmp/crt-loader-needed-x86_64.93Tr2x/loader.so', '-Wl,--as-needed']
        self.assertEqual(['/tmp/crt-loader-needed-x86_64.93Tr2x/loader.so'], exporter.unreplayable_paths(stale, sdk))
        shipped = ['-Wl,--no-as-needed', '@SDK@/lib/crt-loader-import.so', '@OBJECTS@', '-L@SDK@/lib', '-o', '@OUTPUT@']
        self.assertEqual([], exporter.unreplayable_paths(shipped, sdk))
        for temporary in ('/var/folders/ab/cd/T/x.o', '-Wl,-rpath,/private/tmp/y', '-I/tmp/inc', '--out=/var/tmp/o'):
            with self.subTest(temporary=temporary):
                self.assertTrue(exporter.unreplayable_paths([temporary], sdk))


class FullPolicy(unittest.TestCase):
    def fixture(self, target_os, arch):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        sdk = Path(temp.name).resolve()
        suffix = {'linux': '.so', 'macos': '.dylib', 'windows': '.dll'}[target_os]
        paths = {f'lib/lib{name}.a' for name in (*full.UPPER, *full.COMPANIONS, *full.SKIA, *full.MEDIA)}
        paths.update(('LICENSE.md', full.crt_full_profile.SIDECAR, 'share/crt/web-fonts.conf',
                      'include/include/core/SkSurface.h', 'share/fonts/crtweb/test.ttf',
                      'share/licenses/font.txt', 'share/licenses/webkit.txt', 'share/licenses/source.txt',
                      'share/crt/font-recipe.json'))
        if target_os == 'linux':
            paths.update(('lib/libxkbcommon.a', 'lib/libxdg-shell-protocol.a'))
        if target_os == 'windows':
            paths.update(('include/crt-win32-shim/mingw_w64_compat.h', 'include/crt-mingw-w64-headers/_mingw.h',
                          'lib/libcrtweb.dll.a'))
            paths.update(f'lib/lib{name}_dll.dll.a' for name in full.UPPER)
            paths.update(f'bin/lib{name}.dll' for name in (*full.UPPER, 'crtweb'))
        else:
            paths.update(f'lib/lib{name}{suffix}' for name in (*full.UPPER, 'crtweb'))
        paths.update(full.WEB_DIR + '/' + name + ('.exe' if target_os == 'windows' else '')
                     for name in full.WEB_WORKERS)
        private = full.WEB_DIR + '/lib/private' + suffix
        web_records = {name: 'share/crt/' + name + '.json' for name in ('security', 'sbom', 'source_correspondence')}
        web_records['source_offer'] = 'share/licenses/source.txt'
        paths.update((*web_records.values(), private))
        for path in paths:
            (sdk / path).parent.mkdir(parents=True, exist_ok=True)
            (sdk / path).touch()
        (sdk / 'share/crt/font-recipe.json').write_text(json.dumps({'files': {'test.ttf': 'hash'}}))
        manifest = {'stage': '06-web', 'target': {'os': target_os, 'arch': arch}, 'web_runtime': web_records,
                    'external_prerequisites': [{'id': 'os-test-dependency'}], 'redistributed_dependencies': [
                        {'name': 'webkit', 'notices': ['share/licenses/source.txt', 'share/licenses/webkit.txt'],
                         'runtime_artifacts': [private]},
                        {'name': 'crtweb-fonts', 'notices': ['share/licenses/font.txt'],
                         'provenance': 'share/crt/font-recipe.json'}]}
        profile = {'target': manifest['target'], 'capabilities': full.crt_full_profile.CAPABILITIES}
        return sdk, manifest, profile, full.library_paths(sdk, target_os)

    def test_all_targets_separate_web_link_input_worker_resources_and_notices(self):
        for os_name, arch in (('linux', 'x86_64'), ('linux', 'aarch64'), ('macos', 'aarch64'),
                              ('windows', 'x86_64'), ('windows', 'aarch64')):
            with self.subTest(os=os_name, arch=arch):
                sdk, manifest, profile, libraries = self.fixture(os_name, arch)
                policy = full.full_policy(sdk, manifest, profile, libraries)
                self.assertEqual('full', policy['profile'])
                self.assertEqual(manifest['external_prerequisites'], policy['external_prerequisites'])
                self.assertNotIn('static', libraries['crtweb'])
                web = policy['components']['crtweb']['linkage']
                self.assertEqual({'shared'}, web.keys())
                self.assertEqual(['@SDK@/' + libraries['crtweb']['shared']], web['shared']['link_argv'])
                self.assertEqual([libraries['crtweb']['shared_runtime']], web['shared']['shared_runtime'])
                self.assertEqual([], policy['components']['crtweb_view']['linkage']['static']['link_argv'])
                runtime = policy['web_runtime']
                if os_name == 'windows':
                    self.assertEqual(['libexec/crtweb/lib', 'bin'], web['shared']['dll_search'])
                    self.assertNotIn('dll_search', policy['components']['crtweb_view']['linkage']['shared'])
                else:
                    self.assertNotIn('dll_search', web['shared'])
                self.assertEqual(set(full.WEB_WORKERS), runtime['workers'].keys())
                self.assertEqual(['share/fonts/crtweb/test.ttf'], runtime['font_files'])
                self.assertIn('share/licenses/source.txt', policy['notices'])
                self.assertTrue(all(name.endswith('.exe') == (os_name == 'windows')
                                    for name in runtime['workers'].values()))
                self.assertNotIn(str(sdk), json.dumps(policy))

    def test_static_closure_and_shared_crt_selection(self):
        sdk, manifest, profile, libraries = self.fixture('linux', 'aarch64')
        policy = full.full_policy(sdk, manifest, profile, libraries)
        self.assertEqual('aarch64-linux-gnu', policy['host_library_directory']['multiarch'])
        static = policy['components']['crtui_skia_media']['linkage']['static']
        self.assertEqual('-Wl,--start-group', static['link_argv'][0])
        self.assertEqual('-Wl,--end-group', static['link_argv'][-1])
        self.assertLess(static['link_argv'].index('@SDK@/lib/libcrtmedia.a'),
                        static['link_argv'].index('@SDK@/lib/libavformat.a'))
        self.assertIn('@HOST_LIBDIR@/libva.so.2', static['system_link_argv'])
        self.assertIn('-Wl,--exclude-libs,ALL', static['system_link_argv'])
        shared = policy['components']['crtui_skia_media']['linkage']['shared']
        self.assertIn('@SDK@/lib/libcrtui_skia_media.a', shared['link_argv'])
        self.assertIn('@SDK@/lib/libcrtmedia.so', shared['link_argv'])
        self.assertNotIn('@SDK@/lib/libavformat.a', shared['link_argv'])
        self.assertEqual('cxx', policy['components']['crtui_vector']['link_driver'])
        self.assertEqual([], policy['components']['crtui_vector']['compile_cxx'])
        self.assertEqual({'static'}, policy['components']['crtui_vector']['linkage'].keys())

    def test_windows_skia_compile_flags_are_component_scoped(self):
        sdk, manifest, profile, libraries = self.fixture('windows', 'aarch64')
        policy = full.full_policy(sdk, manifest, profile, libraries)
        skia = policy['components']['crtgfx_skia']
        self.assertIn('-DSK_BUILD_FOR_UNIX', skia['compile_cxx'])
        self.assertIn('-DCRTGFX_HAVE_D3D12', skia['compile_cxx'])
        self.assertIn('-Wl,d3dcompiler.lib', skia['linkage']['shared']['system_link_argv'])
        self.assertEqual([], policy['components']['crtmedia']['compile_cxx'])
        self.assertEqual('lib/libcrtweb.dll.a', libraries['crtweb']['shared'])
        self.assertEqual('bin/libcrtweb.dll', libraries['crtweb']['shared_runtime'])

    def test_invalid_full_runtime_references_fail_closed(self):
        sdk, manifest, profile, libraries = self.fixture('macos', 'aarch64')
        for path in ('/etc/passwd', 'C:/absolute', 'share/../LICENSE.md', 'share\\licenses\\webkit.txt'):
            with self.subTest(path=path), self.assertRaisesRegex(ValueError, 'invalid Full SDK path'):
                full.installed_path(sdk, path)
        for name in ('libexec/crtweb/NetworkProcess', 'share/fonts/crtweb/test.ttf', 'share/licenses/webkit.txt'):
            with self.subTest(name=name):
                (sdk / name).unlink()
                with self.assertRaisesRegex(ValueError, 'missing Full SDK file'):
                    full.full_policy(sdk, manifest, profile, libraries)
                (sdk / name).touch()


if __name__ == '__main__':
    unittest.main()
