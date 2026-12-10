enable clip_distances;

struct VSInput {
    pos: vec3<f32>,
    normal: vec3<f32>,
    uv: vec2<f32>,
    color: vec4<f32>,
    positionBoneIndex: i32,
    normalBoneIndex: i32,
    joints: vec4<u32>,
    weights: vec4<f32>,
    tangent: vec4<f32>,
}

struct VSOutput {
    pos: vec4<f32>,
    uv: vec2<f32>,
    color: vec4<f32>,
    fogFactor: f32,
    eyeDepth: f32,
    normal: vec3<f32>,
    viewVector: vec3<f32>,
    lightDirection: vec3<f32>,
    worldPositionAndDynamicLights: vec4<f32>,
    worldNormal: vec3<f32>,
    tangent: vec4<f32>,
    worldTangentAndNormalMapScale: vec4<f32>,
    surfaceMaterial: vec4<f32>,
    clipDist: f32,
}

struct Skinning {
    mvp: mat4x4<f32>,
    bodyOriginAndScale: vec4<f32>,
    boneScaleAndRestPoseScale: vec4<f32>,
    palette: vec4<u32>,
    lightDirection: vec4<f32>,
    fogParameters: vec4<f32>,
    textureCoordinateMode: vec4<u32>,
    chromeParameters: vec4<f32>,
    textureCoordinateParameters: vec4<f32>,
    eyePosition: vec4<f32>,
    vertexToWorldRows: array<vec4<f32>, 3>,
    surfaceMaterial: vec4<f32>,
}

struct boneRows {
    u0040_data: array<vec4<f32>>,
}

struct VertexOutput {
    @builtin(position) member: vec4<f32>,
    @location(0) member_1: vec2<f32>,
    @location(1) member_2: vec4<f32>,
    @location(2) member_3: f32,
    @location(3) member_4: f32,
    @location(4) member_5: vec3<f32>,
    @location(5) member_6: vec3<f32>,
    @location(6) @interpolate(flat) member_7: vec3<f32>,
    @location(7) member_8: vec4<f32>,
    @location(8) member_9: vec3<f32>,
    @location(9) member_10: vec4<f32>,
    @location(10) member_11: vec4<f32>,
    @location(11) @interpolate(flat) member_12: vec4<f32>,
    @builtin(clip_distances) member_13: array<f32, 1>,
}

@group(1) @binding(0) 
var<uniform> unnamed: Skinning;
@group(0) @binding(0) 
var<storage> boneRows_1: boneRows;
var<private> input_u002e_pos_1: vec3<f32>;
var<private> input_u002e_normal_1: vec3<f32>;
var<private> input_u002e_uv_1: vec2<f32>;
var<private> input_u002e_color_1: vec4<f32>;
var<private> input_u002e_positionBoneIndex_1: i32;
var<private> input_u002e_normalBoneIndex_1: i32;
var<private> input_u002e_joints_1: vec4<u32>;
var<private> input_u002e_weights_1: vec4<f32>;
var<private> input_u002e_tangent_1: vec4<f32>;
var<private> u0040_entryPointOutput_u002e_pos: vec4<f32> = vec4<f32>(0f, 0f, 0f, 1f);
var<private> u0040_entryPointOutput_u002e_uv: vec2<f32>;
var<private> u0040_entryPointOutput_u002e_color: vec4<f32>;
var<private> u0040_entryPointOutput_u002e_fogFactor: f32;
var<private> u0040_entryPointOutput_u002e_eyeDepth: f32;
var<private> u0040_entryPointOutput_u002e_normal: vec3<f32>;
var<private> u0040_entryPointOutput_u002e_viewVector: vec3<f32>;
var<private> u0040_entryPointOutput_u002e_lightDirection: vec3<f32>;
var<private> u0040_entryPointOutput_u002e_worldPositionAndDynamicLights: vec4<f32>;
var<private> u0040_entryPointOutput_u002e_worldNormal: vec3<f32>;
var<private> u0040_entryPointOutput_u002e_tangent: vec4<f32>;
var<private> u0040_entryPointOutput_u002e_worldTangentAndNormalMapScale: vec4<f32>;
var<private> u0040_entryPointOutput_u002e_surfaceMaterial: vec4<f32>;
var<private> u0040_entryPointOutput_u002e_clipDist: array<f32, 1> = array<f32, 1>();

fn RollOffChannel_u0028_f1_u003b_f1_u003b(value: ptr<function, f32>, knee: ptr<function, f32>) -> f32 {
    var range: f32;

    let _e68 = (*knee);
    range = (1f - _e68);
    let _e70 = (*value);
    let _e71 = (*knee);
    let _e73 = (*knee);
    let _e74 = range;
    let _e75 = (*value);
    let _e76 = (*knee);
    let _e80 = range;
    let _e86 = (*value);
    return select(_e86, (_e73 + (_e74 * (1f - exp((-(max((_e75 - _e76), 0f)) / _e80))))), (_e70 > _e71));
}

fn RollOffHighlight_u0028_vf3_u003b_f1_u003b(color: ptr<function, vec3<f32>>, knee_1: ptr<function, f32>) -> vec3<f32> {
    var param: f32;
    var param_1: f32;
    var param_2: f32;
    var param_3: f32;
    var param_4: f32;
    var param_5: f32;

    let _e74 = (*color)[0u];
    param = _e74;
    let _e75 = (*knee_1);
    param_1 = _e75;
    let _e76 = RollOffChannel_u0028_f1_u003b_f1_u003b((&param), (&param_1));
    let _e78 = (*color)[1u];
    param_2 = _e78;
    let _e79 = (*knee_1);
    param_3 = _e79;
    let _e80 = RollOffChannel_u0028_f1_u003b_f1_u003b((&param_2), (&param_3));
    let _e82 = (*color)[2u];
    param_4 = _e82;
    let _e83 = (*knee_1);
    param_5 = _e83;
    let _e84 = RollOffChannel_u0028_f1_u003b_f1_u003b((&param_4), (&param_5));
    return clamp(vec3<f32>(_e76, _e80, _e84), vec3(0f), vec3(1f));
}

fn RollsOffHighlight_u0028_f1_u003b(knee_2: ptr<function, f32>) -> bool {
    let _e66 = (*knee_2);
    let _e68 = (*knee_2);
    return ((_e66 > 0f) && (_e68 < 1f));
}

fn getTextureCoordinates_u0028_vf2_u003b_vf3_u003b(restCoordinates: ptr<function, vec2<f32>>, normal: ptr<function, vec3<f32>>) -> vec2<f32> {
    var mode: u32;
    var chromeWave: f32;
    var chromeWave2_: f32;
    var chromeLight: vec2<f32>;
    var offset: vec2<f32>;
    var u: f32;
    var lightDot: f32;
    var scale: f32;
    var uScale: f32;
    var lightScale: f32;
    var waveScale: f32;
    var coordinate: f32;
    var coordinate_1: f32;

    let _e82 = unnamed.textureCoordinateMode[0u];
    mode = _e82;
    let _e85 = unnamed.chromeParameters[0u];
    chromeWave = _e85;
    let _e88 = unnamed.chromeParameters[1u];
    chromeWave2_ = _e88;
    let _e90 = unnamed.chromeParameters;
    chromeLight = _e90.zw;
    let _e93 = unnamed.textureCoordinateParameters;
    offset = _e93.xy;
    let _e95 = mode;
    if (_e95 == 1u) {
        let _e98 = (*normal)[2u];
        let _e100 = chromeWave;
        let _e103 = (*normal)[1u];
        let _e105 = chromeWave;
        return vec2<f32>(((_e98 * 0.5f) + _e100), ((_e103 * 0.5f) + (_e105 * 2f)));
    }
    let _e109 = mode;
    if (_e109 == 2u) {
        let _e112 = (*normal)[2u];
        let _e114 = (*normal)[0u];
        let _e117 = chromeWave2_;
        let _e121 = (*normal)[1u];
        let _e123 = (*normal)[0u];
        let _e125 = chromeWave2_;
        return vec2<f32>((((_e112 + _e114) * 0.8f) + (_e117 * 2f)), ((_e121 + _e123) + (_e125 * 3f)));
    }
    let _e129 = mode;
    if (_e129 == 3u) {
        let _e131 = (*normal);
        u = dot(_e131, vec3<f32>(0f, -0.1f, -0.8f));
        let _e133 = u;
        let _e134 = u;
        return vec2<f32>(_e133, (1f - _e134));
    }
    let _e137 = mode;
    let _e139 = mode;
    if ((_e137 == 4u) || (_e139 == 5u)) {
        let _e142 = (*normal);
        let _e143 = chromeLight;
        lightDot = dot(_e142, vec3<f32>(_e143.x, _e143.y, 1f));
        let _e148 = mode;
        scale = select(2.5f, 0.5f, (_e148 == 4u));
        let _e151 = mode;
        uScale = select(3f, 0.5f, (_e151 == 4u));
        let _e154 = mode;
        lightScale = select(5f, 3f, (_e154 == 4u));
        let _e157 = mode;
        waveScale = select(1f, 3f, (_e157 == 4u));
        let _e160 = lightDot;
        let _e162 = (*normal)[1u];
        let _e163 = uScale;
        let _e167 = chromeLight[1u];
        let _e168 = lightScale;
        let _e171 = lightDot;
        let _e174 = (*normal)[2u];
        let _e175 = scale;
        let _e178 = chromeWave;
        let _e179 = waveScale;
        let _e183 = offset;
        return (vec2<f32>(((_e160 + (_e162 * _e163)) + (_e167 * _e168)), (((1f - _e171) - (_e174 * _e175)) - (_e178 * _e179))) + _e183);
    }
    let _e185 = mode;
    if (_e185 == 6u) {
        let _e188 = (*normal)[2u];
        let _e190 = (*normal)[0u];
        let _e193 = chromeWave2_;
        coordinate = (((_e188 + _e190) * 0.8f) + (_e193 * 2f));
        let _e196 = coordinate;
        return vec2(_e196);
    }
    let _e198 = mode;
    if (_e198 == 7u) {
        let _e201 = (*normal)[2u];
        let _e203 = (*normal)[0u];
        let _e208 = unnamed.textureCoordinateParameters[2u];
        coordinate_1 = (((_e201 + _e203) * 0.8f) + _e208);
        let _e210 = coordinate_1;
        return vec2(_e210);
    }
    let _e212 = mode;
    if (_e212 == 8u) {
        let _e214 = (*normal);
        let _e216 = (*restCoordinates);
        let _e218 = offset;
        return ((_e214.xy * _e216) + _e218);
    }
    let _e220 = mode;
    if (_e220 == 9u) {
        let _e223 = (*normal)[2u];
        let _e227 = (*normal)[1u];
        return vec2<f32>(((_e223 * 0.5f) + 0.2f), ((_e227 * 0.5f) + 0.5f));
    }
    let _e231 = (*restCoordinates);
    return _e231;
}

fn loadBone_u0028_u1_u003b_vf4_u003b_vf4_u003b_vf4_u003b(boneIndex: ptr<function, u32>, row0_: ptr<function, vec4<f32>>, row1_: ptr<function, vec4<f32>>, row2_: ptr<function, vec4<f32>>) {
    var row: u32;

    let _e72 = unnamed.palette[0u];
    let _e73 = (*boneIndex);
    row = (_e72 + (_e73 * 3u));
    let _e76 = row;
    let _e79 = boneRows_1.u0040_data[_e76];
    (*row0_) = _e79;
    let _e80 = row;
    let _e84 = boneRows_1.u0040_data[(_e80 + 1u)];
    (*row1_) = _e84;
    let _e85 = row;
    let _e89 = boneRows_1.u0040_data[(_e85 + 2u)];
    (*row2_) = _e89;
    return;
}

fn transformNormal_u0028_vf3_u003b_i1_u003b(normal_1: ptr<function, vec3<f32>>, boneIndex_1: ptr<function, i32>) -> vec3<f32> {
    var row0_1: vec4<f32>;
    var row1_1: vec4<f32>;
    var row2_1: vec4<f32>;
    var param_6: u32;
    var param_7: vec4<f32>;
    var param_8: vec4<f32>;
    var param_9: vec4<f32>;

    let _e74 = (*boneIndex_1);
    let _e76 = (*boneIndex_1);
    let _e79 = unnamed.palette[1u];
    if ((_e74 < 0i) || (_e76 >= bitcast<i32>(_e79))) {
        let _e83 = (*normal_1);
        return _e83;
    }
    let _e84 = (*boneIndex_1);
    param_6 = bitcast<u32>(_e84);
    loadBone_u0028_u1_u003b_vf4_u003b_vf4_u003b_vf4_u003b((&param_6), (&param_7), (&param_8), (&param_9));
    let _e86 = param_7;
    row0_1 = _e86;
    let _e87 = param_8;
    row1_1 = _e87;
    let _e88 = param_9;
    row2_1 = _e88;
    let _e89 = row0_1;
    let _e91 = (*normal_1);
    let _e93 = row1_1;
    let _e95 = (*normal_1);
    let _e97 = row2_1;
    let _e99 = (*normal_1);
    return vec3<f32>(dot(_e89.xyz, _e91), dot(_e93.xyz, _e95), dot(_e97.xyz, _e99));
}

fn placeBody_u0028_vf3_u003b(transformed: ptr<function, vec3<f32>>) -> vec3<f32> {
    let _e68 = unnamed.palette[2u];
    if (_e68 != 0u) {
        let _e71 = unnamed.bodyOriginAndScale;
        let _e73 = (*transformed);
        let _e76 = unnamed.bodyOriginAndScale[3u];
        (*transformed) = (_e71.xyz + (_e73 * _e76));
    }
    let _e79 = (*transformed);
    return _e79;
}

fn transformPosition_u0028_vf3_u003b_i1_u003b(position: ptr<function, vec3<f32>>, boneIndex_2: ptr<function, i32>) -> vec3<f32> {
    var row0_2: vec4<f32>;
    var row1_2: vec4<f32>;
    var row2_2: vec4<f32>;
    var param_10: u32;
    var param_11: vec4<f32>;
    var param_12: vec4<f32>;
    var param_13: vec4<f32>;
    var restScale: f32;
    var restPosition: vec4<f32>;
    var transformed_1: vec3<f32>;
    var param_14: vec3<f32>;

    let _e78 = (*boneIndex_2);
    let _e80 = (*boneIndex_2);
    let _e83 = unnamed.palette[1u];
    if ((_e78 < 0i) || (_e80 >= bitcast<i32>(_e83))) {
        let _e87 = (*position);
        return _e87;
    }
    let _e88 = (*boneIndex_2);
    param_10 = bitcast<u32>(_e88);
    loadBone_u0028_u1_u003b_vf4_u003b_vf4_u003b_vf4_u003b((&param_10), (&param_11), (&param_12), (&param_13));
    let _e90 = param_11;
    row0_2 = _e90;
    let _e91 = param_12;
    row1_2 = _e91;
    let _e92 = param_13;
    row2_2 = _e92;
    let _e95 = unnamed.boneScaleAndRestPoseScale[0u];
    if (_e95 == 1f) {
        let _e99 = unnamed.boneScaleAndRestPoseScale[1u];
        let _e103 = unnamed.boneScaleAndRestPoseScale[1u];
        restScale = select(1f, _e103, (_e99 != 0f));
        let _e105 = (*position);
        let _e106 = restScale;
        let _e107 = (_e105 * _e106);
        restPosition = vec4<f32>(_e107.x, _e107.y, _e107.z, 1f);
        let _e112 = row0_2;
        let _e113 = restPosition;
        let _e115 = row1_2;
        let _e116 = restPosition;
        let _e118 = row2_2;
        let _e119 = restPosition;
        transformed_1 = vec3<f32>(dot(_e112, _e113), dot(_e115, _e116), dot(_e118, _e119));
    } else {
        let _e122 = row0_2;
        let _e124 = (*position);
        let _e126 = row1_2;
        let _e128 = (*position);
        let _e130 = row2_2;
        let _e132 = (*position);
        transformed_1 = vec3<f32>(dot(_e122.xyz, _e124), dot(_e126.xyz, _e128), dot(_e130.xyz, _e132));
        let _e135 = transformed_1;
        let _e138 = unnamed.boneScaleAndRestPoseScale[0u];
        let _e141 = row0_2[3u];
        let _e143 = row1_2[3u];
        let _e145 = row2_2[3u];
        transformed_1 = ((_e135 * _e138) + vec3<f32>(_e141, _e143, _e145));
    }
    let _e148 = transformed_1;
    param_14 = _e148;
    let _e149 = placeBody_u0028_vf3_u003b((&param_14));
    return _e149;
}

fn skinWeightedNormal_u0028_vf3_u003b_vu4_u003b_vf4_u003b(normal_2: ptr<function, vec3<f32>>, joints: ptr<function, vec4<u32>>, weights: ptr<function, vec4<f32>>) -> vec3<f32> {
    var transformed_2: vec3<f32>;
    var k: u32;
    var row0_3: vec4<f32>;
    var row1_3: vec4<f32>;
    var row2_3: vec4<f32>;
    var param_15: u32;
    var param_16: vec4<f32>;
    var param_17: vec4<f32>;
    var param_18: vec4<f32>;
    var restScale_1: f32;
    var skinScale: f32;
    var lengthSquared: f32;

    transformed_2 = vec3<f32>(0f, 0f, 0f);
    k = 0u;
    loop {
        let _e80 = k;
        if (_e80 < 4u) {
            let _e82 = k;
            let _e84 = (*weights)[_e82];
            let _e86 = k;
            let _e88 = (*joints)[_e86];
            let _e91 = unnamed.palette[1u];
            if ((_e84 > 0f) && (_e88 < _e91)) {
                let _e94 = k;
                let _e96 = (*joints)[_e94];
                param_15 = _e96;
                loadBone_u0028_u1_u003b_vf4_u003b_vf4_u003b_vf4_u003b((&param_15), (&param_16), (&param_17), (&param_18));
                let _e97 = param_16;
                row0_3 = _e97;
                let _e98 = param_17;
                row1_3 = _e98;
                let _e99 = param_18;
                row2_3 = _e99;
                let _e100 = k;
                let _e102 = (*weights)[_e100];
                let _e103 = row0_3;
                let _e105 = (*normal_2);
                let _e107 = row1_3;
                let _e109 = (*normal_2);
                let _e111 = row2_3;
                let _e113 = (*normal_2);
                let _e117 = transformed_2;
                transformed_2 = (_e117 + (vec3<f32>(dot(_e103.xyz, _e105), dot(_e107.xyz, _e109), dot(_e111.xyz, _e113)) * _e102));
            }
            continue;
        } else {
            break;
        }
        continuing {
            let _e119 = k;
            k = (_e119 + bitcast<u32>(1i));
        }
    }
    let _e124 = unnamed.boneScaleAndRestPoseScale[1u];
    let _e128 = unnamed.boneScaleAndRestPoseScale[1u];
    restScale_1 = select(1f, _e128, (_e124 != 0f));
    let _e132 = unnamed.boneScaleAndRestPoseScale[0u];
    let _e134 = restScale_1;
    let _e137 = unnamed.boneScaleAndRestPoseScale[0u];
    skinScale = select(_e137, _e134, (_e132 == 1f));
    let _e139 = skinScale;
    let _e140 = transformed_2;
    transformed_2 = (_e140 / vec3(_e139));
    let _e144 = (*weights)[1u];
    if (_e144 > 0f) {
        let _e146 = transformed_2;
        let _e147 = transformed_2;
        lengthSquared = dot(_e146, _e147);
        let _e149 = lengthSquared;
        let _e151 = transformed_2;
        let _e152 = lengthSquared;
        let _e155 = transformed_2;
        transformed_2 = select(_e155, (_e151 * inverseSqrt(_e152)), vec3((_e149 > 0.000000000000000000000001f)));
    }
    let _e158 = transformed_2;
    return _e158;
}

fn skinWeightedPosition_u0028_vf3_u003b_vu4_u003b_vf4_u003b(position_1: ptr<function, vec3<f32>>, joints_1: ptr<function, vec4<u32>>, weights_1: ptr<function, vec4<f32>>) -> vec3<f32> {
    var bindPosition: vec4<f32>;
    var transformed_3: vec3<f32>;
    var k_1: u32;
    var row0_4: vec4<f32>;
    var row1_4: vec4<f32>;
    var row2_4: vec4<f32>;
    var param_19: u32;
    var param_20: vec4<f32>;
    var param_21: vec4<f32>;
    var param_22: vec4<f32>;
    var param_23: vec3<f32>;

    let _e79 = (*position_1);
    bindPosition = vec4<f32>(_e79.x, _e79.y, _e79.z, 1f);
    transformed_3 = vec3<f32>(0f, 0f, 0f);
    k_1 = 0u;
    loop {
        let _e84 = k_1;
        if (_e84 < 4u) {
            let _e86 = k_1;
            let _e88 = (*weights_1)[_e86];
            let _e90 = k_1;
            let _e92 = (*joints_1)[_e90];
            let _e95 = unnamed.palette[1u];
            if ((_e88 > 0f) && (_e92 < _e95)) {
                let _e98 = k_1;
                let _e100 = (*joints_1)[_e98];
                param_19 = _e100;
                loadBone_u0028_u1_u003b_vf4_u003b_vf4_u003b_vf4_u003b((&param_19), (&param_20), (&param_21), (&param_22));
                let _e101 = param_20;
                row0_4 = _e101;
                let _e102 = param_21;
                row1_4 = _e102;
                let _e103 = param_22;
                row2_4 = _e103;
                let _e104 = k_1;
                let _e106 = (*weights_1)[_e104];
                let _e107 = row0_4;
                let _e108 = bindPosition;
                let _e110 = row1_4;
                let _e111 = bindPosition;
                let _e113 = row2_4;
                let _e114 = bindPosition;
                let _e118 = transformed_3;
                transformed_3 = (_e118 + (vec3<f32>(dot(_e107, _e108), dot(_e110, _e111), dot(_e113, _e114)) * _e106));
            }
            continue;
        } else {
            break;
        }
        continuing {
            let _e120 = k_1;
            k_1 = (_e120 + bitcast<u32>(1i));
        }
    }
    let _e123 = transformed_3;
    param_23 = _e123;
    let _e124 = placeBody_u0028_vf3_u003b((&param_23));
    return _e124;
}

fn u0040_main_u0028_struct_u002d_VSInput_u002d_vf3_u002d_vf3_u002d_vf2_u002d_vf4_u002d_i1_u002d_i1_u002d_vu4_u002d_vf4_u002d_vf41_u003b(input: ptr<function, VSInput>) -> VSOutput {
    var skinnedPosition: vec3<f32>;
    var param_24: vec3<f32>;
    var param_25: vec4<u32>;
    var param_26: vec4<f32>;
    var skinnedNormal: vec3<f32>;
    var param_27: vec3<f32>;
    var param_28: vec4<u32>;
    var param_29: vec4<f32>;
    var param_30: vec3<f32>;
    var param_31: i32;
    var param_32: vec3<f32>;
    var param_33: i32;
    var output: VSOutput;
    var param_34: vec2<f32>;
    var param_35: vec3<f32>;
    var luminosity: f32;
    var param_36: f32;
    var param_37: vec3<f32>;
    var param_38: f32;
    var range_1: f32;
    var position_2: vec4<f32>;
    var normalMapped: bool;
    var skinnedTangent: vec3<f32>;
    var param_39: vec3<f32>;
    var param_40: vec4<u32>;
    var param_41: vec4<f32>;

    let _e94 = (*input).weights[0u];
    if (_e94 > 0f) {
        let _e97 = (*input).pos;
        param_24 = _e97;
        let _e99 = (*input).joints;
        param_25 = _e99;
        let _e101 = (*input).weights;
        param_26 = _e101;
        let _e102 = skinWeightedPosition_u0028_vf3_u003b_vu4_u003b_vf4_u003b((&param_24), (&param_25), (&param_26));
        skinnedPosition = _e102;
        let _e104 = (*input).normal;
        param_27 = _e104;
        let _e106 = (*input).joints;
        param_28 = _e106;
        let _e108 = (*input).weights;
        param_29 = _e108;
        let _e109 = skinWeightedNormal_u0028_vf3_u003b_vu4_u003b_vf4_u003b((&param_27), (&param_28), (&param_29));
        skinnedNormal = _e109;
    } else {
        let _e111 = (*input).pos;
        param_30 = _e111;
        let _e113 = (*input).positionBoneIndex;
        param_31 = _e113;
        let _e114 = transformPosition_u0028_vf3_u003b_i1_u003b((&param_30), (&param_31));
        skinnedPosition = _e114;
        let _e116 = (*input).normal;
        param_32 = _e116;
        let _e118 = (*input).normalBoneIndex;
        param_33 = _e118;
        let _e119 = transformNormal_u0028_vf3_u003b_i1_u003b((&param_32), (&param_33));
        skinnedNormal = _e119;
    }
    let _e120 = skinnedPosition;
    let _e126 = unnamed.mvp;
    output.pos = (vec4<f32>(_e120.x, _e120.y, _e120.z, 1f) * transpose(_e126));
    let _e131 = (*input).uv;
    param_34 = _e131;
    let _e132 = skinnedNormal;
    param_35 = _e132;
    let _e133 = getTextureCoordinates_u0028_vf2_u003b_vf3_u003b((&param_34), (&param_35));
    output.uv = _e133;
    let _e136 = (*input).color;
    output.color = _e136;
    let _e140 = unnamed.palette[3u];
    if (_e140 == 1u) {
        let _e142 = skinnedNormal;
        let _e144 = unnamed.lightDirection;
        luminosity = max(((dot(_e142, _e144.xyz) * 0.8f) + 0.4f), 0.2f);
        let _e151 = output.color;
        let _e153 = luminosity;
        let _e157 = clamp((_e151.xyz * _e153), vec3(0f), vec3(1f));
        output.color[0u] = _e157.x;
        output.color[1u] = _e157.y;
        output.color[2u] = _e157.z;
        let _e169 = unnamed.lightDirection[3u];
        param_36 = _e169;
        let _e170 = RollsOffHighlight_u0028_f1_u003b((&param_36));
        if _e170 {
            let _e172 = (*input).color;
            let _e174 = luminosity;
            param_37 = (_e172.xyz * _e174);
            let _e178 = unnamed.lightDirection[3u];
            param_38 = _e178;
            let _e179 = RollOffHighlight_u0028_vf3_u003b_f1_u003b((&param_37), (&param_38));
            output.color[0u] = _e179.x;
            output.color[1u] = _e179.y;
            output.color[2u] = _e179.z;
        }
    }
    let _e191 = output.pos[3u];
    output.clipDist = (_e191 - 1f);
    let _e196 = unnamed.fogParameters[1u];
    let _e199 = unnamed.fogParameters[0u];
    range_1 = (_e196 - _e199);
    let _e201 = range_1;
    let _e205 = unnamed.fogParameters[1u];
    let _e208 = output.pos[3u];
    let _e211 = range_1;
    output.fogFactor = select(1f, clamp(((_e205 - abs(_e208)) / _e211), 0f, 1f), (_e201 > 0.001f));
    let _e218 = output.pos[3u];
    output.eyeDepth = abs(_e218);
    let _e221 = skinnedNormal;
    output.normal = _e221;
    let _e224 = unnamed.eyePosition;
    let _e226 = skinnedPosition;
    output.viewVector = (_e224.xyz - _e226);
    let _e230 = unnamed.lightDirection;
    output.lightDirection = _e230.xyz;
    let _e234 = unnamed.surfaceMaterial;
    output.surfaceMaterial = _e234;
    let _e236 = skinnedPosition;
    position_2 = vec4<f32>(_e236.x, _e236.y, _e236.z, 1f);
    let _e243 = unnamed.vertexToWorldRows[0i];
    let _e244 = position_2;
    let _e248 = unnamed.vertexToWorldRows[1i];
    let _e249 = position_2;
    let _e253 = unnamed.vertexToWorldRows[2i];
    let _e254 = position_2;
    let _e258 = unnamed.palette[3u];
    output.worldPositionAndDynamicLights = vec4<f32>(dot(_e243, _e244), dot(_e248, _e249), dot(_e253, _e254), select(0f, 1f, (_e258 == 3u)));
    let _e265 = unnamed.vertexToWorldRows[0i];
    let _e267 = skinnedNormal;
    let _e271 = unnamed.vertexToWorldRows[1i];
    let _e273 = skinnedNormal;
    let _e277 = unnamed.vertexToWorldRows[2i];
    let _e279 = skinnedNormal;
    output.worldNormal = vec3<f32>(dot(_e265.xyz, _e267), dot(_e271.xyz, _e273), dot(_e277.xyz, _e279));
    let _e285 = unnamed.palette[3u];
    let _e289 = (*input).weights[0u];
    let _e294 = (*input).tangent[3u];
    let _e299 = unnamed.textureCoordinateParameters[3u];
    normalMapped = ((((_e285 >= 2u) && (_e289 > 0f)) && (_e294 != 0f)) && (_e299 != 0f));
    skinnedTangent = vec3<f32>(0f, 0f, 0f);
    let _e302 = normalMapped;
    if _e302 {
        let _e304 = (*input).tangent;
        param_39 = _e304.xyz;
        let _e307 = (*input).joints;
        param_40 = _e307;
        let _e309 = (*input).weights;
        param_41 = _e309;
        let _e310 = skinWeightedNormal_u0028_vf3_u003b_vu4_u003b_vf4_u003b((&param_39), (&param_40), (&param_41));
        skinnedTangent = _e310;
    }
    let _e311 = skinnedTangent;
    let _e312 = normalMapped;
    let _e315 = (*input).tangent[3u];
    output.tangent = vec4<f32>(_e311.x, _e311.y, _e311.z, select(0f, sign(_e315), _e312));
    let _e325 = unnamed.vertexToWorldRows[0i];
    let _e327 = skinnedTangent;
    let _e331 = unnamed.vertexToWorldRows[1i];
    let _e333 = skinnedTangent;
    let _e337 = unnamed.vertexToWorldRows[2i];
    let _e339 = skinnedTangent;
    let _e341 = normalMapped;
    let _e344 = unnamed.textureCoordinateParameters[3u];
    output.worldTangentAndNormalMapScale = vec4<f32>(dot(_e325.xyz, _e327), dot(_e331.xyz, _e333), dot(_e337.xyz, _e339), select(0f, _e344, _e341));
    let _e348 = output;
    return _e348;
}

fn main_1() {
    var input_1: VSInput;
    var flattenTemp: VSOutput;
    var param_42: VSInput;

    let _e68 = input_u002e_pos_1;
    input_1.pos = _e68;
    let _e70 = input_u002e_normal_1;
    input_1.normal = _e70;
    let _e72 = input_u002e_uv_1;
    input_1.uv = _e72;
    let _e74 = input_u002e_color_1;
    input_1.color = _e74;
    let _e76 = input_u002e_positionBoneIndex_1;
    input_1.positionBoneIndex = _e76;
    let _e78 = input_u002e_normalBoneIndex_1;
    input_1.normalBoneIndex = _e78;
    let _e80 = input_u002e_joints_1;
    input_1.joints = _e80;
    let _e82 = input_u002e_weights_1;
    input_1.weights = _e82;
    let _e84 = input_u002e_tangent_1;
    input_1.tangent = _e84;
    let _e86 = input_1;
    param_42 = _e86;
    let _e87 = u0040_main_u0028_struct_u002d_VSInput_u002d_vf3_u002d_vf3_u002d_vf2_u002d_vf4_u002d_i1_u002d_i1_u002d_vu4_u002d_vf4_u002d_vf41_u003b((&param_42));
    flattenTemp = _e87;
    let _e89 = flattenTemp.pos;
    u0040_entryPointOutput_u002e_pos = _e89;
    let _e91 = flattenTemp.uv;
    u0040_entryPointOutput_u002e_uv = _e91;
    let _e93 = flattenTemp.color;
    u0040_entryPointOutput_u002e_color = _e93;
    let _e95 = flattenTemp.fogFactor;
    u0040_entryPointOutput_u002e_fogFactor = _e95;
    let _e97 = flattenTemp.eyeDepth;
    u0040_entryPointOutput_u002e_eyeDepth = _e97;
    let _e99 = flattenTemp.normal;
    u0040_entryPointOutput_u002e_normal = _e99;
    let _e101 = flattenTemp.viewVector;
    u0040_entryPointOutput_u002e_viewVector = _e101;
    let _e103 = flattenTemp.lightDirection;
    u0040_entryPointOutput_u002e_lightDirection = _e103;
    let _e105 = flattenTemp.worldPositionAndDynamicLights;
    u0040_entryPointOutput_u002e_worldPositionAndDynamicLights = _e105;
    let _e107 = flattenTemp.worldNormal;
    u0040_entryPointOutput_u002e_worldNormal = _e107;
    let _e109 = flattenTemp.tangent;
    u0040_entryPointOutput_u002e_tangent = _e109;
    let _e111 = flattenTemp.worldTangentAndNormalMapScale;
    u0040_entryPointOutput_u002e_worldTangentAndNormalMapScale = _e111;
    let _e113 = flattenTemp.surfaceMaterial;
    u0040_entryPointOutput_u002e_surfaceMaterial = _e113;
    let _e115 = flattenTemp.clipDist;
    u0040_entryPointOutput_u002e_clipDist[0i] = _e115;
    return;
}

@vertex 
fn main(@location(0) input_u002e_pos: vec3<f32>, @location(1) input_u002e_normal: vec3<f32>, @location(2) input_u002e_uv: vec2<f32>, @location(3) input_u002e_color: vec4<f32>, @location(4) input_u002e_positionBoneIndex: i32, @location(5) input_u002e_normalBoneIndex: i32, @location(6) input_u002e_joints: vec4<u32>, @location(7) input_u002e_weights: vec4<f32>, @location(8) input_u002e_tangent: vec4<f32>) -> VertexOutput {
    input_u002e_pos_1 = input_u002e_pos;
    input_u002e_normal_1 = input_u002e_normal;
    input_u002e_uv_1 = input_u002e_uv;
    input_u002e_color_1 = input_u002e_color;
    input_u002e_positionBoneIndex_1 = input_u002e_positionBoneIndex;
    input_u002e_normalBoneIndex_1 = input_u002e_normalBoneIndex;
    input_u002e_joints_1 = input_u002e_joints;
    input_u002e_weights_1 = input_u002e_weights;
    input_u002e_tangent_1 = input_u002e_tangent;
    main_1();
    let _e32 = u0040_entryPointOutput_u002e_pos;
    let _e33 = u0040_entryPointOutput_u002e_uv;
    let _e34 = u0040_entryPointOutput_u002e_color;
    let _e35 = u0040_entryPointOutput_u002e_fogFactor;
    let _e36 = u0040_entryPointOutput_u002e_eyeDepth;
    let _e37 = u0040_entryPointOutput_u002e_normal;
    let _e38 = u0040_entryPointOutput_u002e_viewVector;
    let _e39 = u0040_entryPointOutput_u002e_lightDirection;
    let _e40 = u0040_entryPointOutput_u002e_worldPositionAndDynamicLights;
    let _e41 = u0040_entryPointOutput_u002e_worldNormal;
    let _e42 = u0040_entryPointOutput_u002e_tangent;
    let _e43 = u0040_entryPointOutput_u002e_worldTangentAndNormalMapScale;
    let _e44 = u0040_entryPointOutput_u002e_surfaceMaterial;
    let _e45 = u0040_entryPointOutput_u002e_clipDist;
    return VertexOutput(_e32, _e33, _e34, _e35, _e36, _e37, _e38, _e39, _e40, _e41, _e42, _e43, _e44, _e45);
}
