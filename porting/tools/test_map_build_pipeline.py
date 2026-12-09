"""Exercise resume, invalidation and deployment without compiling a real map."""
import json
from pathlib import Path
import struct
import uuid
import shutil
import unittest
from unittest.mock import patch
import map_build_pipeline as pipeline

class PipelineTests(unittest.TestCase):
    def test_resource_policy_never_changes_quality(self):
        self.assertEqual(pipeline.resource_budget('auto', 12, False), (12, 0x4000))
        self.assertEqual(pipeline.resource_budget('auto', 12, True), (4, 0x40))
        self.assertEqual(pipeline.resource_budget('background', 2, False), (2, 0x40))
        self.assertEqual(pipeline.resource_budget('throughput', 8, True), (8, 0x4000))

    def setUp(self):
        root = pipeline.ROOT / 'porting' / ('pipeline_test_' + uuid.uuid4().hex)
        root.mkdir()
        self.addCleanup(shutil.rmtree, root)
        self.base, self.tools, self.game = [root / x for x in ('base', 'tools', 'game')]
        for path in (self.base, self.tools, self.game / 'maps'):
            path.mkdir(parents=True)
        for name in ('vbsp.exe', 'vvis.exe', 'vrad.exe', 'vvis_dll.dll', 'vrad_dll.dll'):
            (self.tools / name).write_bytes(name.encode())
        self.vmf = self.base / 'test.vmf'
        self.vmf.write_text('world\n{\n"id" "1"\n}\nentity\n{\n"id" "2"\n'
                            '"classname" "light_environment"\n"_light" "255 220 180 400"\n}\n')
        self.manifest()
        self.calls = []
        self.fail_hdr = False
        self.patches = [patch.object(pipeline, 'BASE', self.base),
                        patch.object(pipeline, 'TOOLS', self.tools),
                        patch.object(pipeline, 'GAME', self.game),
                        patch.object(pipeline, 'run_stage', self.stage),
                        patch.object(pipeline, 'game_running', return_value=True)]
        for p in self.patches:
            p.start(); self.addCleanup(p.stop)

    def manifest(self):
        (self.base / 'manifest.json').write_text(json.dumps([{'name': 'test',
            'vmf': str(self.vmf), 'prepared_sha256': pipeline.digest(self.vmf)}]))

    def stage(self, command, log, threads):
        stage = 'onlyents' if '-onlyents' in command else (
            'ldr' if '-ldr' in command else 'hdr' if '-hdr' in command else Path(command[0]).stem)
        self.calls.append(stage)
        log.write_text('1 seconds elapsed\n')
        if stage == 'hdr' and self.fail_hdr:
            return 1
        target = Path(command[-1]).with_suffix('.bsp')
        data = bytearray(1052)
        data[:4] = b'VBSP'
        for index in (8, 53):
            struct.pack_into('<4i', data, 8 + 16 * index, 1036, 8, 1, 0)
        target.write_bytes(data)
        return 0

    def run_build(self, **kwargs):
        kwargs.setdefault('profile', 'balanced')
        return pipeline.compile_maps(['test'], threads=2, **kwargs)

    def test_resume_hdr_without_repeating_ldr_geometry_or_vis(self):
        self.fail_hdr = True
        self.assertEqual(self.run_build(), 1)
        self.fail_hdr = False
        self.calls.clear()
        self.assertEqual(self.run_build(), 0)
        self.assertEqual(self.calls, ['hdr'])

    def test_light_change_reuses_geometry_and_refreshes_entities(self):
        self.run_build()
        self.vmf.write_text(self.vmf.read_text().replace('180 400', '180 350'))
        self.manifest(); self.calls.clear()
        self.run_build()
        self.assertEqual(self.calls, ['onlyents', 'ldr', 'hdr'])

    def test_new_quality_keeps_geometry_but_relights(self):
        self.run_build(); self.calls.clear()
        self.run_build(profile='final')
        self.assertEqual(self.calls, ['onlyents', 'ldr', 'hdr'])

    def test_preview_to_final_keeps_vbsp_but_rebuilds_visibility(self):
        self.run_build(profile='preview'); self.calls.clear()
        self.run_build(profile='final')
        self.assertEqual(self.calls, ['vvis', 'onlyents', 'ldr', 'hdr'])

    def test_vvis_dll_change_keeps_geometry_and_invalidates_lighting(self):
        self.run_build(); self.calls.clear()
        (self.tools / 'vvis_dll.dll').write_bytes(b'new visibility compiler')
        self.run_build()
        self.assertEqual(self.calls, ['vvis', 'onlyents', 'ldr', 'hdr'])

    def test_vvis_executable_change_invalidates_downstream_lighting(self):
        self.run_build(); self.calls.clear()
        (self.tools / 'vvis.exe').write_bytes(b'new visibility executable')
        self.run_build()
        self.assertEqual(self.calls, ['vvis', 'onlyents', 'ldr', 'hdr'])

    def test_vrad_change_preserves_geometry_and_visibility(self):
        self.run_build(); self.calls.clear()
        (self.tools / 'vrad_dll.dll').write_bytes(b'new light compiler')
        self.run_build()
        self.assertEqual(self.calls, ['onlyents', 'ldr', 'hdr'])

    def test_vrad_executable_change_invalidates_both_lighting_modes(self):
        self.run_build(); self.calls.clear()
        (self.tools / 'vrad.exe').write_bytes(b'new light executable')
        self.run_build()
        self.assertEqual(self.calls, ['onlyents', 'ldr', 'hdr'])

    def test_resources_do_not_invalidate_completed_work(self):
        self.run_build(resources='background'); self.calls.clear()
        self.run_build(resources='auto')
        self.assertEqual(self.calls, [])

    def create_v1_products(self):
        """Frozen old on-disk schema, including its broader geometry key."""
        from prepare_l4d2_maps import blocks, keys
        text = self.vmf.read_text()
        geometry = ''.join(text[start:end] for kind, start, end in blocks(text)
                           if kind != 'entity')
        # Preserve whitespace outside the light entity in this fixture.
        start, end = next((a, b) for kind, a, b in blocks(text) if kind == 'entity')
        geometry = text[:start] + text[end:]
        settings = pipeline.PROFILES['balanced']
        identity = pipeline.key(['pipeline-v1', '1', geometry,
                                 pipeline.digest(self.tools/'vbsp.exe'),
                                 pipeline.digest(self.tools/'vvis_dll.dll'), False])
        light = pipeline.key([pipeline.digest(self.vmf), pipeline.digest(self.tools/'vrad_dll.dll'), settings])
        directory = self.base/'build_cache/test'/identity
        directory.mkdir(parents=True)
        flags = ['-StaticPropLighting', '-StaticPropPolys', '-textureshadows',
                 '-bounce', '20', '-extrasky', '2', '-staticpropsamplescale', '1']
        paths = {}
        for name, args in [('vbsp', []), ('vvis', []), ('ldr', ['-ldr']+flags), ('hdr', ['-hdr']+flags)]:
            tool = 'vrad' if name in ('ldr', 'hdr') else name
            stage_identity = light if tool == 'vrad' else identity
            product = directory/(name+'_'+stage_identity+'.bsp')
            log = directory/(name+'.log')
            self.stage([str(self.tools/(tool+'.exe')), *args, str(product)], log, 2)
            pipeline.save(product.with_suffix('.json'), {
                'signature': pipeline.key([stage_identity, name, args, pipeline.digest(self.tools/(tool+'.exe'))]),
                'sha256': pipeline.digest(product),
                'stage': {'tool':tool,'stage':name,'exit_code':0,'failed':False,'log':str(log),'seconds':1}})
            paths[name] = product
        self.calls.clear()
        return paths

    def test_v1_migration_preserves_all_verified_stages(self):
        self.create_v1_products()
        self.run_build()
        self.assertEqual(self.calls, [])

    def test_v1_migration_rejects_lighting_after_upstream_failure(self):
        paths = self.create_v1_products()
        path = paths['vvis'].with_suffix('.json')
        metadata = json.loads(path.read_text())
        metadata['stage'].update(exit_code=1, failed=True)
        pipeline.save(path, metadata)
        self.run_build()
        self.assertEqual(self.calls, ['vvis', 'onlyents', 'ldr', 'hdr'])

    def test_game_open_keeps_installed_map_untouched(self):
        target = self.game / 'maps/test.bsp'
        target.write_bytes(b'live map')
        self.run_build(install=True)
        self.assertEqual(target.read_bytes(), b'live map')
        record = json.loads((self.base / 'compile_results.json').read_text())[0]
        self.assertEqual(record['status'], 'built_pending_install')

    def test_checkpoint_corruption_is_not_accepted(self):
        self.run_build()
        checkpoint = next((self.base / 'build_cache').rglob('hdr_*.bsp'))
        checkpoint.write_bytes(b'partial')
        self.calls.clear(); self.run_build()
        self.assertEqual(self.calls, ['hdr'])

    def test_pause_prevents_compilation(self):
        (self.base / 'PAUSED_BY_USER').touch()
        with self.assertRaises(RuntimeError): self.run_build()
        self.assertEqual(self.calls, [])

    def test_geometry_change_invalidates_all_stages(self):
        self.run_build()
        self.vmf.write_text(self.vmf.read_text().replace('"id" "1"', '"id" "3"'))
        self.manifest(); self.calls.clear(); self.run_build()
        self.assertEqual(self.calls, ['vbsp', 'vvis', 'onlyents', 'ldr', 'hdr'])

    def test_install_closed_game_preserves_backup(self):
        target = self.game / 'maps/test.bsp'
        target.write_bytes(b'old map')
        with patch.object(pipeline, 'game_running', return_value=False):
            self.run_build(install=True)
        self.assertTrue(pipeline.lighting_valid(target))
        self.assertEqual(next((self.base / 'backup').rglob('test.bsp')).read_bytes(), b'old map')

    def test_pause_at_stage_boundary_keeps_successful_checkpoint(self):
        original = self.stage
        def pause_after_vvis(command, log, threads):
            code = original(command, log, threads)
            if Path(command[0]).stem == 'vvis':
                (self.base / 'PAUSED_BY_USER').touch()
            return code
        with patch.object(pipeline, 'run_stage', pause_after_vvis):
            self.assertEqual(self.run_build(), 2)
        self.assertEqual(self.calls, ['vbsp', 'vvis'])
        (self.base / 'PAUSED_BY_USER').unlink()
        self.calls.clear(); self.run_build()
        self.assertEqual(self.calls, ['onlyents', 'ldr', 'hdr'])

if __name__ == '__main__':
    unittest.main()
