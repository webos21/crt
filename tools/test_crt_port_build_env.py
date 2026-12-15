"""Port runtime search must not shadow the host's macOS libraries."""
import importlib.util
import os
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

SPEC = importlib.util.spec_from_file_location('crt_port_build', Path(__file__).resolve().parent / 'crt-port-build.py')
port_build = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(port_build)

LIB = '/work/sdk/dev/lib'


class RuntimeLibrarySearchTest(unittest.TestCase):
    def test_macos_never_uses_the_variable_that_shadows_system_libraries(self):
        env = {'HOME': '/Users/runner', 'DYLD_LIBRARY_PATH': '/ambient'}
        port_build.apply_runtime_library_search(env, 'macos', LIB)
        self.assertNotIn('DYLD_LIBRARY_PATH', env)
        parts = env['DYLD_FALLBACK_LIBRARY_PATH'].split(os.pathsep)
        self.assertEqual(parts[0], LIB)
        # dyld's own defaults stay reachable, because setting the variable replaces them
        self.assertEqual(parts[1:], ['/Users/runner/lib', '/usr/local/lib', '/usr/lib'])

    def test_an_existing_fallback_list_is_kept_without_re_adding_defaults_and_without_duplicates(self):
        env = {'DYLD_FALLBACK_LIBRARY_PATH': os.pathsep.join(['/opt/x', LIB])}
        port_build.apply_runtime_library_search(env, 'macos', LIB)
        self.assertEqual(env['DYLD_FALLBACK_LIBRARY_PATH'].split(os.pathsep), [LIB, '/opt/x'])
        port_build.apply_runtime_library_search(env, 'macos', LIB)
        self.assertEqual(env['DYLD_FALLBACK_LIBRARY_PATH'].split(os.pathsep), [LIB, '/opt/x'])

    def test_macos_without_a_home_adds_only_the_absolute_defaults(self):
        env = {}
        port_build.apply_runtime_library_search(env, 'macos', LIB)
        self.assertEqual(env['DYLD_FALLBACK_LIBRARY_PATH'].split(os.pathsep), [LIB, '/usr/local/lib', '/usr/lib'])

    def test_macos_port_tests_keep_fallback_and_prefer_port_specific_dirs(self):
        port_prefix = Path(LIB).parent
        lib_dir = str(port_prefix / 'lib')
        extra_dirs = [str(Path('/port/one')), str(Path('/port/two'))]
        original = {'DYLD_LIBRARY_PATH': '/ambient-override',
                    'DYLD_FALLBACK_LIBRARY_PATH': os.pathsep.join([lib_dir, '/ambient-fallback'])}
        env = port_build.port_test_env(original, port_prefix, 'macos', extra_dirs)
        self.assertNotIn('DYLD_LIBRARY_PATH', env)
        self.assertEqual(env['DYLD_FALLBACK_LIBRARY_PATH'].split(os.pathsep),
                         extra_dirs + [lib_dir, '/ambient-fallback'])
        self.assertEqual(original['DYLD_LIBRARY_PATH'], '/ambient-override')

    def test_linux_keeps_its_ld_library_path_in_front(self):
        env = {'LD_LIBRARY_PATH': '/ambient'}
        port_build.apply_runtime_library_search(env, 'linux', LIB)
        self.assertEqual(env['LD_LIBRARY_PATH'], LIB + os.pathsep + '/ambient')
        self.assertEqual(port_build.apply_runtime_library_search({}, 'linux', LIB)['LD_LIBRARY_PATH'], LIB)

    def test_windows_is_untouched(self):
        env = {'PATH': 'x'}
        port_build.apply_runtime_library_search(env, 'windows', LIB)
        self.assertEqual(env, {'PATH': 'x'})

    def test_windows_mksh_build_does_not_inherit_cxx_dll_linkage_for_c(self):
        with tempfile.TemporaryDirectory() as scratch:
            root = Path(scratch)
            recipe = {'name': 'freetype', 'build': {'configure_args': [], 'make_args': []}}
            env = dict(CRT_SYSROOT=str(root), CC='crt-cc', CXX='crt-c++',
                       AR='llvm-ar', RANLIB='llvm-ranlib', NM='llvm-nm',
                       CRT_CXX_RUNTIME_LINKAGE='shared')
            with patch.object(port_build, 'is_native_windows_configure', return_value=True), \
                 patch.object(port_build, 'run') as run:
                port_build.build_configure_port(root, root, root, root / 'prefix',
                                                recipe, env, 'windows', 'x86_64-w64-mingw32',
                                                use_crt_shell=True, jobs=2)
                self.assertEqual([call.args[3].split(': ')[1] for call in run.call_args_list],
                                 ['configure', 'make', 'make install'])
                for call in run.call_args_list:
                    self.assertEqual(call.args[2]['CRT_RUNTIME_LINKAGE'], 'static')
                    self.assertEqual(call.args[2]['CRT_CXX_RUNTIME_LINKAGE'], 'shared')
                self.assertNotIn('CRT_RUNTIME_LINKAGE', env)


if __name__ == '__main__':
    unittest.main()
