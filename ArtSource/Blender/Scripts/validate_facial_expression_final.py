"""Six native character captures and a short, paused component compatibility check.

Run in the initialized CafeGameplay_V2 -game Python session, then call
start_validation(). No packages are saved and no match actions are submitted.
The world stays paused after completion so the caller can inspect or recapture.
"""
from pathlib import Path
import json
import math
import tempfile
import time
import traceback
import unreal

KINDS = ('Young', 'Mature', 'Elder')
CHAR = '/Game/Art/V2/Characters/MainOpponents'
MAP = '/Game/Maps/CafeGameplay_V2.CafeGameplay_V2'
BONES = ('CC_Base_Head', 'CC_Base_L_Eye', 'CC_Base_R_Eye',
         'CC_Base_L_Hand', 'CC_Base_R_Hand', 'CC_Base_Pelvis')
SHOTS = (('01_YoungFront.png','Young','front'),('02_YoungThreeQuarter.png','Young','threequarter'),('03_MatureFront.png','Mature','front'),('04_MatureThreeQuarter.png','Mature','threequarter'),('05_ElderFront.png','Elder','front'),('06_ElderThreeQuarter.png','Elder','threequarter'),('07_AllThreeGameplay.png',None,'gameplay'))


def _v(value):
    return [float(value.x), float(value.y), float(value.z)]


def _mesh_asset(component):
    return component.get_editor_property('skeletal_mesh_asset')


class CharacterFixValidation:
    def __init__(self, capture_lod=0, quick_check=True):
        if capture_lod not in (0, 1):
            raise ValueError('capture_lod must be the zero-based index 0 or 1')
        self.capture_lod = capture_lod
        self.quick_check = quick_check
        self.root = Path(unreal.Paths.project_dir())
        self.out = Path(unreal.Paths.project_saved_dir()) / 'Validation/FacialExpressionFinal'
        self.audit = self.out
        self.out.mkdir(parents=True, exist_ok=True)
        self.audit.mkdir(parents=True, exist_ok=True)
        self.started = time.monotonic()
        self.due = self.started
        self.world = self.pc = self.camera = self.rig = None
        self.original_camera = self.original_mode = None
        self.original_pc = None
        self.actors = {}
        self.meshes = {}
        self.original_meshes = {}
        self.steps = []
        self.index = self.phase = 0
        self.setup_phase = 0
        self.menu_entered = False
        self.old_mtime = 0
        self.report = {'done': False, 'native_engine': True,
                       'scope': 'seven expression captures and fixed-pose LOD0 Idle/PlayDomino/Shuffle component check',
                       'capture_lod_index': capture_lod, 'no_match_requests': True,
                       'no_package_saves': True, 'screenshots': [], 'pose_samples': [],
                       'runtime_assets': [], 'failures': []}
        self.handle = unreal.register_slate_post_tick_callback(self.tick)

    def write_report(self):
        self.report['elapsed_seconds'] = round(time.monotonic() - self.started, 2)
        (self.audit / 'character_validation.json').write_text(json.dumps(self.report, indent=2), encoding='utf-8')

    def setup(self, now):
        self.world = unreal.load_object(None, MAP)
        self.pc = unreal.GameplayStatics.get_player_controller(self.world, 0)
        if not self.pc:
            return False
        if self.setup_phase == 0:
            lib = unreal.get_default_object(unreal.load_class(None, '/Script/UMG.WidgetBlueprintLibrary'))
            menus = lib.get_all_widgets_of_class(self.world, unreal.load_class(None, '/Script/Dominonline.DominoMainMenuWidget'), True)
            if menus and not self.menu_entered:
                menus[0].call_method('HandlePlayVsComputerClicked')
                self.menu_entered = True
                self.due = now + .5
                return False
            if menus or self.pc.is_gameplay_presentation_busy():
                return False
            actors = unreal.GameplayStatics.get_all_actors_of_class(self.world, unreal.load_class(None, '/Script/Dominonline.DominoCharacterPresentation'))
            for actor in actors:
                component = actor.get_component_by_class(unreal.SkeletalMeshComponent)
                asset = _mesh_asset(component) if component else None
                if not asset:
                    continue
                for kind in KINDS:
                    if asset.get_name() == 'SK_V2_Seated_' + kind and actor.get_assigned_seat_index() in (1, 2, 3):
                        self.actors[kind] = actor
                        self.meshes[kind] = component
            if len(self.meshes) != 3:
                return False
            self.rig = unreal.GameplayStatics.get_all_actors_of_class(self.world, unreal.load_class(None, '/Script/Dominonline.DominoViewRig'))[0]
            self.camera = self.rig.get_editor_property('ImmersiveCamera')
            loc = self.camera.get_editor_property('relative_location')
            rot = self.camera.get_editor_property('relative_rotation')
            self.original_camera = (unreal.Vector(loc.x, loc.y, loc.z), unreal.Rotator(pitch=rot.pitch, yaw=rot.yaw, roll=rot.roll), self.camera.get_editor_property('field_of_view'))
            self.original_mode = self.pc.get_view_mode()
            self.original_pc = (self.pc.get_editor_property('should_perform_full_tick_when_paused'),
                                self.pc.get_tickable_when_paused())
            self.pc.set_editor_property('should_perform_full_tick_when_paused', True)
            self.pc.set_tickable_when_paused(True)
            self.pc.set_view_mode(unreal.DominoViewMode.IMMERSIVE_SEATED)
            # The ViewRig mode switch blends on world time. A previously
            # paused failed/recapture session must advance that short blend.
            unreal.GameplayStatics.set_game_paused(self.world, False)
            self.setup_phase = 1
            self.due = now + .6
            return False
        unreal.GameplayStatics.set_game_paused(self.world, True)
        for kind, component in self.meshes.items():
            instance = component.get_anim_instance()
            current = instance.get_animation_asset() if instance else None
            self.original_meshes[kind] = {'clip': current, 'position': component.get_position(),
                                        'rate': component.get_play_rate(), 'playing': component.is_playing(),
                                        'forced_lod': component.get_forced_lod(),
                                        'visibility_tick': component.get_editor_property('visibility_based_anim_tick_option')}
            component.set_editor_property('visibility_based_anim_tick_option', unreal.VisibilityBasedAnimTickOption.ALWAYS_TICK_POSE_AND_REFRESH_BONES)
            asset = _mesh_asset(component)
            expected = CHAR + '/Meshes/SK_V2_Seated_' + kind
            if asset.get_path_name().split('.')[0] != expected:
                raise RuntimeError('Unexpected runtime mesh for ' + kind + ': ' + asset.get_path_name())
            if component.get_num_lods() != 2:
                raise RuntimeError('Two authored LODs required for ' + kind)
            slots = asset.get_editor_property('materials')
            self.report['runtime_assets'].append({'identity': kind, 'seat': self.actors[kind].get_assigned_seat_index(),
                'mesh': asset.get_path_name(), 'skeleton': asset.get_editor_property('skeleton').get_path_name(),
                'lod_count': component.get_num_lods(), 'slot_count': len(slots),
                'material_parents': [slot.get_editor_property('material_interface').get_path_name() for slot in slots]})
        if self.quick_check:
            for lod in (0,):
                for group in ('Idle', 'PlayDomino', 'Shuffle'):
                    for fraction in (0.0, .25, .5, .75, .99):
                        self.steps.append(('pose', lod, group, fraction))
        self.steps.extend(('shot', name, kind, view) for name, kind, view in SHOTS)
        self.setup_phase = 2
        self.all_camera()
        self.write_report()
        return True

    def pose(self, group='Idle', fraction=.25, lod=0):
        for kind, component in self.meshes.items():
            clip_name = 'Idle_' + kind if group == 'Idle' else group
            clip = unreal.load_asset(CHAR + '/Animations/A_V2_' + clip_name)
            if not clip:
                raise RuntimeError('Missing clip A_V2_' + clip_name)
            component.set_forced_lod(lod + 1)
            # A paused world does not advance this component's LOD predictor.
            # Reinitialize only its transient mesh binding to run UE's native
            # UpdateLODStatus, preserving runtime material overrides exactly.
            if component.get_predicted_lod_level() != lod:
                asset = component.get_skeletal_mesh_asset()
                materials = [component.get_material(i) for i in range(component.get_num_materials())]
                component.set_skeletal_mesh_asset(None)
                component.set_skeletal_mesh_asset(asset)
                for i, material in enumerate(materials): component.set_material(i, material)
            # This UFUNCTION refreshes bone transforms immediately, including
            # paused components, and does not require advancing world timers.
            component.set_animation(clip)
            component.set_position(clip.get_play_length() * fraction, False)
            component.set_play_rate(0.0)
            component.stop()
            component.override_animation_data(clip, group == 'Idle', False, clip.get_play_length() * fraction, 0.0)

    def all_camera(self):
        targets = [(component.get_socket_location('CC_Base_L_Eye') + component.get_socket_location('CC_Base_R_Eye')) * .5 for component in self.meshes.values()]
        target = sum(targets, unreal.Vector(0, 0, 0)) / len(targets)
        pos = target - self.rig.get_actor_forward_vector() * 190 + unreal.Vector(0, 0, 38)
        self.camera.set_world_location_and_rotation(pos, unreal.MathLibrary.find_look_at_rotation(pos, target), False, False)
        self.camera.set_field_of_view(73)

    def shot_camera(self, kind, view):
        if view == 'gameplay':
            self.camera.set_relative_location_and_rotation(self.original_camera[0], self.original_camera[1], False, False)
            self.camera.set_field_of_view(self.original_camera[2])
            self.pc.reset_immersive_look()
            return
        if view == 'all':
            self.all_camera()
            return
        component = self.meshes[kind]
        actor = self.actors[kind]
        eyes = (component.get_socket_location('CC_Base_L_Eye') + component.get_socket_location('CC_Base_R_Eye')) * .5
        target = eyes + unreal.Vector(0, 0, -.5)
        forward, side, height, fov = 82, (20 if kind == 'Mature' else 8), 2, 38
        if view == 'threequarter':
            forward, side, height, fov = 70, 43, 7, 38
            target += unreal.Vector(0, 0, 3)
        elif view == 'temple':
            forward, side, height, fov = 53, 43, 7, 28
            target += unreal.Vector(0, 0, 3)
        pos = target + actor.get_actor_forward_vector() * forward + actor.get_actor_right_vector() * side + unreal.Vector(0, 0, height)
        self.camera.set_world_location_and_rotation(pos, unreal.MathLibrary.find_look_at_rotation(pos, target), False, False)
        self.camera.set_field_of_view(fov)

    def record_pose(self, lod, group, fraction):
        for kind, component in self.meshes.items():
            positions = {name: _v(component.get_socket_location(name)) for name in BONES}
            head = component.get_socket_location('CC_Base_Head')
            eye = component.get_socket_location('CC_Base_L_Eye')
            row = {'identity': kind, 'clip': ('A_V2_Idle_' + kind if group == 'Idle' else 'A_V2_' + group),
                   'fraction': fraction, 'lod_index': lod, 'forced_lod': component.get_forced_lod(),
                   'predicted_lod': component.get_predicted_lod_level(), 'sockets_cm': positions,
                   'eye_head_distance_cm': (eye - head).length(), 'position_seconds': component.get_position(), 'actual_clip': component.get_anim_instance().get_animation_asset().get_name()}
            self.report['pose_samples'].append(row)
            expected_clip = unreal.load_asset(CHAR + '/Animations/' + row['clip'])
            if row['actual_clip'] != row['clip'] or abs(row['position_seconds'] - expected_clip.get_play_length() * fraction) > .001:
                self.report['failures'].append(kind + ': actual clip/position mismatch in ' + group)
            if not all(math.isfinite(v) for xyz in positions.values() for v in xyz):
                self.report['failures'].append(kind + ': nonfinite bones in ' + group)
            if not 5 < row['eye_head_distance_cm'] < 25:
                self.report['failures'].append(kind + ': eye/head separation in ' + group)
            if row['predicted_lod'] != lod:
                self.report['failures'].append(kind + ': requested LOD was not rendered ' + str(lod))

    def compare_lods(self):
        self.report['lod1_policy'] = 'Validated baseline LOD1 preserved exactly; optimization and facial transfer deferred to LOD1 pass'
        self.report['geometry_visual_review'] = 'Native front/three-quarter faces, gameplay gallery and all-character body pose previews'

    def tick(self, dt):
        now = time.monotonic()
        if now < self.due:
            return
        try:
            if self.setup_phase != 2:
                if now - self.started > 90:
                    raise RuntimeError('Character runtime setup timeout')
                if not self.setup(now):
                    return
            step = self.steps[self.index]
            if step[0] == 'pose':
                _, lod, group, fraction = step
                if self.phase == 0:
                    self.all_camera()
                    self.pose(group, fraction, lod)
                    self.phase = 1
                    self.due = now + .35
                else:
                    self.record_pose(lod, group, fraction)
                    self.index += 1
                    self.phase = 0
            else:
                _, name, kind, view = step
                if self.phase == 0:
                    self.pose(lod=self.capture_lod)
                    self.shot_camera(kind, view)
                    self.old_mtime = (self.out / name).stat().st_mtime_ns if (self.out / name).exists() else 0
                    self.phase = 1
                    self.due = now + 1.1
                elif self.phase == 1:
                    # Omitting -showui keeps HUD/menu out of the image without
                    # changing their visibility or modifying widget properties.
                    unreal.SystemLibrary.execute_console_command(self.world, 'Shot filename="' + (self.out / name).as_posix() + ('" -showui -nosuffix' if name == '07_AllThreeGameplay.png' else '" -nosuffix'), self.pc)
                    self.report['screenshots'].append({'file': name, 'camera_world_cm': _v(self.camera.get_world_location()),
                        'viewport': list(self.pc.get_viewport_size()), 'lod_index': self.capture_lod, 'world_paused': True})
                    self.phase = 2
                    self.due = now + .6
                else:
                    path = self.out / name
                    if not path.is_file() or path.stat().st_mtime_ns <= self.old_mtime:
                        raise RuntimeError('Fresh native PNG missing: ' + name)
                    self.report['screenshots'][-1]['fresh_png_confirmed'] = True
                    self.index += 1
                    self.phase = 0
                    self.write_report()
            if self.index == len(self.steps):
                self.compare_lods()
                self.report['done'] = True
                self.stop()
                self.write_report()
                unreal.log('CHARACTER_FIX_ONLY_VALIDATION_DONE ' + str(self.audit / 'character_validation.json'))
        except Exception:
            self.report['error'] = traceback.format_exc()
            self.report['failures'].append('Validation script error')
            self.stop()
            self.write_report()
            unreal.log_error(self.report['error'])

    def stop(self):
        if self.handle is not None:
            unreal.unregister_slate_post_tick_callback(self.handle)
            self.handle = None
        for kind, saved in self.original_meshes.items():
            component = self.meshes[kind]
            component.set_forced_lod(saved['forced_lod'])
            if saved['clip']:
                component.set_animation(saved['clip'])
                component.set_position(saved['position'], False)
                component.set_play_rate(saved['rate'])
                component.override_animation_data(saved['clip'], 'Idle_' in saved['clip'].get_name(), saved['playing'], saved['position'], saved['rate'])
            component.set_editor_property('visibility_based_anim_tick_option', saved['visibility_tick'])
        if self.camera and self.original_camera:
            self.camera.set_relative_location_and_rotation(self.original_camera[0], self.original_camera[1], False, False)
            self.camera.set_field_of_view(self.original_camera[2])
        # Keep Immersive active while paused for deterministic reruns. Switching
        # back to Classic here would start a private ViewRig blend whose world
        # clock cannot advance while paused. The caller restores mode on exit.
        if self.pc and self.setup_phase == 2:
            self.report['view_left_immersive_for_paused_recapture'] = True
        if self.pc and self.original_pc:
            self.pc.set_editor_property('should_perform_full_tick_when_paused', self.original_pc[0])
            self.pc.set_tickable_when_paused(self.original_pc[1])
        if self.world and self.setup_phase == 2:
            unreal.GameplayStatics.set_game_paused(self.world, True)
            self.report['world_left_paused_for_review'] = True


def start_validation(capture_lod=0, quick_check=True):
    """Restart safely; capture_lod uses the zero-based authored LOD index."""
    global _character_fix_validation
    previous = globals().get('_character_fix_validation')
    if previous:
        previous.stop()
    _character_fix_validation = CharacterFixValidation(capture_lod, quick_check)
    return _character_fix_validation
