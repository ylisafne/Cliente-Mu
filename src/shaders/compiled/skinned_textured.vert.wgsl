enable clip_distances;

struct VSInput {
    pos: vec3<f32>,
    normal: vec3<f32>,
    uv: vec2<f32>,
    color: vec4<f32>,
    positionBoneIndex: i32,
    normalBoneIndex: i32,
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

    let _e66 = (*knee);
    range = (1f - _e66);
    let _e68 = (*value);
    let _e69 = (*knee);
    let _e71 = (*knee);
    let _e72 = range;
    let _e73 = (*value);
    let _e74 = (*knee);
    let _e78 = range;
    let _e84 = (*value);
    return select(_e84, (_e71 + (_e72 * (1f - exp((-(max((_e73 - _e74), 0f)) / _e78))))), (_e68 > _e69));
}

fn RollOffHighlight_u0028_vf3_u003b_f1_u003b(color: ptr<function, vec3<f32>>, knee_1: ptr<function, f32>) -> vec3<f32> {
    var param: f32;
    var param_1: f32;
    var param_2: f32;
    var param_3: f32;
    var param_4: f32;
    var param_5: f32;

    let _e72 = (*color)[0u];
    param = _e72;
    let _e73 = (*knee_1);
    param_1 = _e73;
    let _e74 = RollOffChannel_u0028_f1_u003b_f1_u003b((&param), (&param_1));
    let _e76 = (*color)[1u];
    param_2 = _e76;
    let _e77 = (*knee_1);
    param_3 = _e77;
    let _e78 = RollOffChannel_u0028_f1_u003b_f1_u003b((&param_2), (&param_3));
    let _e80 = (*color)[2u];
    param_4 = _e80;
    let _e81 = (*knee_1);
    param_5 = _e81;
    let _e82 = RollOffChannel_u0028_f1_u003b_f1_u003b((&param_4), (&param_5));
    return clamp(vec3<f32>(_e74, _e78, _e82), vec3(0f), vec3(1f));
}

fn RollsOffHighlight_u0028_f1_u003b(knee_2: ptr<function, f32>) -> bool {
    let _e64 = (*knee_2);
    let _e66 = (*knee_2);
    return ((_e64 > 0f) && (_e66 < 1f));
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

    let _e80 = unnamed.textureCoordinateMode[0u];
    mode = _e80;
    let _e83 = unnamed.chromeParameters[0u];
    chromeWave = _e83;
    let _e86 = unnamed.chromeParameters[1u];
    chromeWave2_ = _e86;
    let _e88 = unnamed.chromeParameters;
    chromeLight = _e88.zw;
    let _e91 = unnamed.textureCoordinateParameters;
    offset = _e91.xy;
    let _e93 = mode;
    if (_e93 == 1u) {
        let _e96 = (*normal)[2u];
        let _e98 = chromeWave;
        let _e101 = (*normal)[1u];
        let _e103 = chromeWave;
        return vec2<f32>(((_e96 * 0.5f) + _e98), ((_e101 * 0.5f) + (_e103 * 2f)));
    }
    let _e107 = mode;
    if (_e107 == 2u) {
        let _e110 = (*normal)[2u];
        let _e112 = (*normal)[0u];
        let _e115 = chromeWave2_;
        let _e119 = (*normal)[1u];
        let _e121 = (*normal)[0u];
        let _e123 = chromeWave2_;
        return vec2<f32>((((_e110 + _e112) * 0.8f) + (_e115 * 2f)), ((_e119 + _e121) + (_e123 * 3f)));
    }
    let _e127 = mode;
    if (_e127 == 3u) {
        let _e129 = (*normal);
        u = dot(_e129, vec3<f32>(0f, -0.1f, -0.8f));
        let _e131 = u;
        let _e132 = u;
        return vec2<f32>(_e131, (1f - _e132));
    }
    let _e135 = mode;
    let _e137 = mode;
    if ((_e135 == 4u) || (_e137 == 5u)) {
        let _e140 = (*normal);
        let _e141 = chromeLight;
        lightDot = dot(_e140, vec3<f32>(_e141.x, _e141.y, 1f));
        let _e146 = mode;
        scale = select(2.5f, 0.5f, (_e146 == 4u));
        let _e149 = mode;
        uScale = select(3f, 0.5f, (_e149 == 4u));
        let _e152 = mode;
        lightScale = select(5f, 3f, (_e152 == 4u));
        let _e155 = mode;
        waveScale = select(1f, 3f, (_e155 == 4u));
        let _e158 = lightDot;
        let _e160 = (*normal)[1u];
        let _e161 = uScale;
        let _e165 = chromeLight[1u];
        let _e166 = lightScale;
        let _e169 = lightDot;
        let _e172 = (*normal)[2u];
        let _e173 = scale;
        let _e176 = chromeWave;
        let _e177 = waveScale;
        let _e181 = offset;
        return (vec2<f32>(((_e158 + (_e160 * _e161)) + (_e165 * _e166)), (((1f - _e169) - (_e172 * _e173)) - (_e176 * _e177))) + _e181);
    }
    let _e183 = mode;
    if (_e183 == 6u) {
        let _e186 = (*normal)[2u];
        let _e188 = (*normal)[0u];
        let _e191 = chromeWave2_;
        coordinate = (((_e186 + _e188) * 0.8f) + (_e191 * 2f));
        let _e194 = coordinate;
        return vec2(_e194);
    }
    let _e196 = mode;
    if (_e196 == 7u) {
        let _e199 = (*normal)[2u];
        let _e201 = (*normal)[0u];
        let _e206 = unnamed.textureCoordinateParameters[2u];
        coordinate_1 = (((_e199 + _e201) * 0.8f) + _e206);
        let _e208 = coordinate_1;
        return vec2(_e208);
    }
    let _e210 = mode;
    if (_e210 == 8u) {
        let _e212 = (*normal);
        let _e214 = (*restCoordinates);
        let _e216 = offset;
        return ((_e212.xy * _e214) + _e216);
    }
    let _e218 = mode;
    if (_e218 == 9u) {
        let _e221 = (*normal)[2u];
        let _e225 = (*normal)[1u];
        return vec2<f32>(((_e221 * 0.5f) + 0.2f), ((_e225 * 0.5f) + 0.5f));
    }
    let _e229 = (*restCoordinates);
    return _e229;
}

fn loadBone_u0028_u1_u003b_vf4_u003b_vf4_u003b_vf4_u003b(boneIndex: ptr<function, u32>, row0_: ptr<function, vec4<f32>>, row1_: ptr<function, vec4<f32>>, row2_: ptr<function, vec4<f32>>) {
    var row: u32;

    let _e70 = unnamed.palette[0u];
    let _e71 = (*boneIndex);
    row = (_e70 + (_e71 * 3u));
    let _e74 = row;
    let _e77 = boneRows_1.u0040_data[_e74];
    (*row0_) = _e77;
    let _e78 = row;
    let _e82 = boneRows_1.u0040_data[(_e78 + 1u)];
    (*row1_) = _e82;
    let _e83 = row;
    let _e87 = boneRows_1.u0040_data[(_e83 + 2u)];
    (*row2_) = _e87;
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

    let _e72 = (*boneIndex_1);
    let _e74 = (*boneIndex_1);
    let _e77 = unnamed.palette[1u];
    if ((_e72 < 0i) || (_e74 >= bitcast<i32>(_e77))) {
        let _e81 = (*normal_1);
        return _e81;
    }
    let _e82 = (*boneIndex_1);
    param_6 = bitcast<u32>(_e82);
    loadBone_u0028_u1_u003b_vf4_u003b_vf4_u003b_vf4_u003b((&param_6), (&param_7), (&param_8), (&param_9));
    let _e84 = param_7;
    row0_1 = _e84;
    let _e85 = param_8;
    row1_1 = _e85;
    let _e86 = param_9;
    row2_1 = _e86;
    let _e87 = row0_1;
    let _e89 = (*normal_1);
    let _e91 = row1_1;
    let _e93 = (*normal_1);
    let _e95 = row2_1;
    let _e97 = (*normal_1);
    return vec3<f32>(dot(_e87.xyz, _e89), dot(_e91.xyz, _e93), dot(_e95.xyz, _e97));
}

fn placeBody_u0028_vf3_u003b(transformed: ptr<function, vec3<f32>>) -> vec3<f32> {
    let _e66 = unnamed.palette[2u];
    if (_e66 != 0u) {
        let _e69 = unnamed.bodyOriginAndScale;
        let _e71 = (*transformed);
        let _e74 = unnamed.bodyOriginAndScale[3u];
        (*transformed) = (_e69.xyz + (_e71 * _e74));
    }
    let _e77 = (*transformed);
    return _e77;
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

    let _e76 = (*boneIndex_2);
    let _e78 = (*boneIndex_2);
    let _e81 = unnamed.palette[1u];
    if ((_e76 < 0i) || (_e78 >= bitcast<i32>(_e81))) {
        let _e85 = (*position);
        return _e85;
    }
    let _e86 = (*boneIndex_2);
    param_10 = bitcast<u32>(_e86);
    loadBone_u0028_u1_u003b_vf4_u003b_vf4_u003b_vf4_u003b((&param_10), (&param_11), (&param_12), (&param_13));
    let _e88 = param_11;
    row0_2 = _e88;
    let _e89 = param_12;
    row1_2 = _e89;
    let _e90 = param_13;
    row2_2 = _e90;
    let _e93 = unnamed.boneScaleAndRestPoseScale[0u];
    if (_e93 == 1f) {
        let _e97 = unnamed.boneScaleAndRestPoseScale[1u];
        let _e101 = unnamed.boneScaleAndRestPoseScale[1u];
        restScale = select(1f, _e101, (_e97 != 0f));
        let _e103 = (*position);
        let _e104 = restScale;
        let _e105 = (_e103 * _e104);
        restPosition = vec4<f32>(_e105.x, _e105.y, _e105.z, 1f);
        let _e110 = row0_2;
        let _e111 = restPosition;
        let _e113 = row1_2;
        let _e114 = restPosition;
        let _e116 = row2_2;
        let _e117 = restPosition;
        transformed_1 = vec3<f32>(dot(_e110, _e111), dot(_e113, _e114), dot(_e116, _e117));
    } else {
        let _e120 = row0_2;
        let _e122 = (*position);
        let _e124 = row1_2;
        let _e126 = (*position);
        let _e128 = row2_2;
        let _e130 = (*position);
        transformed_1 = vec3<f32>(dot(_e120.xyz, _e122), dot(_e124.xyz, _e126), dot(_e128.xyz, _e130));
        let _e133 = transformed_1;
        let _e136 = unnamed.boneScaleAndRestPoseScale[0u];
        let _e139 = row0_2[3u];
        let _e141 = row1_2[3u];
        let _e143 = row2_2[3u];
        transformed_1 = ((_e133 * _e136) + vec3<f32>(_e139, _e141, _e143));
    }
    let _e146 = transformed_1;
    param_14 = _e146;
    let _e147 = placeBody_u0028_vf3_u003b((&param_14));
    return _e147;
}

fn u0040_main_u0028_struct_u002d_VSInput_u002d_vf3_u002d_vf3_u002d_vf2_u002d_vf4_u002d_i1_u002d_i11_u003b(input: ptr<function, VSInput>) -> VSOutput {
    var skinnedPosition: vec3<f32>;
    var param_15: vec3<f32>;
    var param_16: i32;
    var skinnedNormal: vec3<f32>;
    var param_17: vec3<f32>;
    var param_18: i32;
    var output: VSOutput;
    var param_19: vec2<f32>;
    var param_20: vec3<f32>;
    var luminosity: f32;
    var param_21: f32;
    var param_22: vec3<f32>;
    var param_23: f32;
    var range_1: f32;
    var position_1: vec4<f32>;

    let _e80 = (*input).pos;
    param_15 = _e80;
    let _e82 = (*input).positionBoneIndex;
    param_16 = _e82;
    let _e83 = transformPosition_u0028_vf3_u003b_i1_u003b((&param_15), (&param_16));
    skinnedPosition = _e83;
    let _e85 = (*input).normal;
    param_17 = _e85;
    let _e87 = (*input).normalBoneIndex;
    param_18 = _e87;
    let _e88 = transformNormal_u0028_vf3_u003b_i1_u003b((&param_17), (&param_18));
    skinnedNormal = _e88;
    let _e89 = skinnedPosition;
    let _e95 = unnamed.mvp;
    output.pos = (vec4<f32>(_e89.x, _e89.y, _e89.z, 1f) * transpose(_e95));
    let _e100 = (*input).uv;
    param_19 = _e100;
    let _e101 = skinnedNormal;
    param_20 = _e101;
    let _e102 = getTextureCoordinates_u0028_vf2_u003b_vf3_u003b((&param_19), (&param_20));
    output.uv = _e102;
    let _e105 = (*input).color;
    output.color = _e105;
    let _e109 = unnamed.palette[3u];
    if (_e109 == 1u) {
        let _e111 = skinnedNormal;
        let _e113 = unnamed.lightDirection;
        luminosity = max(((dot(_e111, _e113.xyz) * 0.8f) + 0.4f), 0.2f);
        let _e120 = output.color;
        let _e122 = luminosity;
        let _e126 = clamp((_e120.xyz * _e122), vec3(0f), vec3(1f));
        output.color[0u] = _e126.x;
        output.color[1u] = _e126.y;
        output.color[2u] = _e126.z;
        let _e138 = unnamed.lightDirection[3u];
        param_21 = _e138;
        let _e139 = RollsOffHighlight_u0028_f1_u003b((&param_21));
        if _e139 {
            let _e141 = (*input).color;
            let _e143 = luminosity;
            param_22 = (_e141.xyz * _e143);
            let _e147 = unnamed.lightDirection[3u];
            param_23 = _e147;
            let _e148 = RollOffHighlight_u0028_vf3_u003b_f1_u003b((&param_22), (&param_23));
            output.color[0u] = _e148.x;
            output.color[1u] = _e148.y;
            output.color[2u] = _e148.z;
        }
    }
    let _e160 = output.pos[3u];
    output.clipDist = (_e160 - 1f);
    let _e165 = unnamed.fogParameters[1u];
    let _e168 = unnamed.fogParameters[0u];
    range_1 = (_e165 - _e168);
    let _e170 = range_1;
    let _e174 = unnamed.fogParameters[1u];
    let _e177 = output.pos[3u];
    let _e180 = range_1;
    output.fogFactor = select(1f, clamp(((_e174 - abs(_e177)) / _e180), 0f, 1f), (_e170 > 0.001f));
    let _e187 = output.pos[3u];
    output.eyeDepth = abs(_e187);
    let _e190 = skinnedNormal;
    output.normal = _e190;
    let _e193 = unnamed.eyePosition;
    let _e195 = skinnedPosition;
    output.viewVector = (_e193.xyz - _e195);
    let _e199 = unnamed.lightDirection;
    output.lightDirection = _e199.xyz;
    let _e203 = unnamed.surfaceMaterial;
    output.surfaceMaterial = _e203;
    let _e205 = skinnedPosition;
    position_1 = vec4<f32>(_e205.x, _e205.y, _e205.z, 1f);
    let _e212 = unnamed.vertexToWorldRows[0i];
    let _e213 = position_1;
    let _e217 = unnamed.vertexToWorldRows[1i];
    let _e218 = position_1;
    let _e222 = unnamed.vertexToWorldRows[2i];
    let _e223 = position_1;
    let _e227 = unnamed.palette[3u];
    output.worldPositionAndDynamicLights = vec4<f32>(dot(_e212, _e213), dot(_e217, _e218), dot(_e222, _e223), select(0f, 1f, (_e227 == 3u)));
    let _e234 = unnamed.vertexToWorldRows[0i];
    let _e236 = skinnedNormal;
    let _e240 = unnamed.vertexToWorldRows[1i];
    let _e242 = skinnedNormal;
    let _e246 = unnamed.vertexToWorldRows[2i];
    let _e248 = skinnedNormal;
    output.worldNormal = vec3<f32>(dot(_e234.xyz, _e236), dot(_e240.xyz, _e242), dot(_e246.xyz, _e248));
    output.tangent = vec4<f32>(0f, 0f, 0f, 0f);
    let _e255 = unnamed.vertexToWorldRows[0i];
    let _e260 = unnamed.vertexToWorldRows[1i];
    let _e265 = unnamed.vertexToWorldRows[2i];
    let _e270 = unnamed.textureCoordinateParameters[3u];
    output.worldTangentAndNormalMapScale = vec4<f32>(dot(_e255.xyz, vec3<f32>(0f, 0f, 0f)), dot(_e260.xyz, vec3<f32>(0f, 0f, 0f)), dot(_e265.xyz, vec3<f32>(0f, 0f, 0f)), select(0f, _e270, false));
    let _e274 = output;
    return _e274;
}

fn main_1() {
    var input_1: VSInput;
    var flattenTemp: VSOutput;
    var param_24: VSInput;

    let _e66 = input_u002e_pos_1;
    input_1.pos = _e66;
    let _e68 = input_u002e_normal_1;
    input_1.normal = _e68;
    let _e70 = input_u002e_uv_1;
    input_1.uv = _e70;
    let _e72 = input_u002e_color_1;
    input_1.color = _e72;
    let _e74 = input_u002e_positionBoneIndex_1;
    input_1.positionBoneIndex = _e74;
    let _e76 = input_u002e_normalBoneIndex_1;
    input_1.normalBoneIndex = _e76;
    let _e78 = input_1;
    param_24 = _e78;
    let _e79 = u0040_main_u0028_struct_u002d_VSInput_u002d_vf3_u002d_vf3_u002d_vf2_u002d_vf4_u002d_i1_u002d_i11_u003b((&param_24));
    flattenTemp = _e79;
    let _e81 = flattenTemp.pos;
    u0040_entryPointOutput_u002e_pos = _e81;
    let _e83 = flattenTemp.uv;
    u0040_entryPointOutput_u002e_uv = _e83;
    let _e85 = flattenTemp.color;
    u0040_entryPointOutput_u002e_color = _e85;
    let _e87 = flattenTemp.fogFactor;
    u0040_entryPointOutput_u002e_fogFactor = _e87;
    let _e89 = flattenTemp.eyeDepth;
    u0040_entryPointOutput_u002e_eyeDepth = _e89;
    let _e91 = flattenTemp.normal;
    u0040_entryPointOutput_u002e_normal = _e91;
    let _e93 = flattenTemp.viewVector;
    u0040_entryPointOutput_u002e_viewVector = _e93;
    let _e95 = flattenTemp.lightDirection;
    u0040_entryPointOutput_u002e_lightDirection = _e95;
    let _e97 = flattenTemp.worldPositionAndDynamicLights;
    u0040_entryPointOutput_u002e_worldPositionAndDynamicLights = _e97;
    let _e99 = flattenTemp.worldNormal;
    u0040_entryPointOutput_u002e_worldNormal = _e99;
    let _e101 = flattenTemp.tangent;
    u0040_entryPointOutput_u002e_tangent = _e101;
    let _e103 = flattenTemp.worldTangentAndNormalMapScale;
    u0040_entryPointOutput_u002e_worldTangentAndNormalMapScale = _e103;
    let _e105 = flattenTemp.surfaceMaterial;
    u0040_entryPointOutput_u002e_surfaceMaterial = _e105;
    let _e107 = flattenTemp.clipDist;
    u0040_entryPointOutput_u002e_clipDist[0i] = _e107;
    return;
}

@vertex 
fn main(@location(0) input_u002e_pos: vec3<f32>, @location(1) input_u002e_normal: vec3<f32>, @location(2) input_u002e_uv: vec2<f32>, @location(3) input_u002e_color: vec4<f32>, @location(4) input_u002e_positionBoneIndex: i32, @location(5) input_u002e_normalBoneIndex: i32) -> VertexOutput {
    input_u002e_pos_1 = input_u002e_pos;
    input_u002e_normal_1 = input_u002e_normal;
    input_u002e_uv_1 = input_u002e_uv;
    input_u002e_color_1 = input_u002e_color;
    input_u002e_positionBoneIndex_1 = input_u002e_positionBoneIndex;
    input_u002e_normalBoneIndex_1 = input_u002e_normalBoneIndex;
    main_1();
    let _e26 = u0040_entryPointOutput_u002e_pos;
    let _e27 = u0040_entryPointOutput_u002e_uv;
    let _e28 = u0040_entryPointOutput_u002e_color;
    let _e29 = u0040_entryPointOutput_u002e_fogFactor;
    let _e30 = u0040_entryPointOutput_u002e_eyeDepth;
    let _e31 = u0040_entryPointOutput_u002e_normal;
    let _e32 = u0040_entryPointOutput_u002e_viewVector;
    let _e33 = u0040_entryPointOutput_u002e_lightDirection;
    let _e34 = u0040_entryPointOutput_u002e_worldPositionAndDynamicLights;
    let _e35 = u0040_entryPointOutput_u002e_worldNormal;
    let _e36 = u0040_entryPointOutput_u002e_tangent;
    let _e37 = u0040_entryPointOutput_u002e_worldTangentAndNormalMapScale;
    let _e38 = u0040_entryPointOutput_u002e_surfaceMaterial;
    let _e39 = u0040_entryPointOutput_u002e_clipDist;
    return VertexOutput(_e26, _e27, _e28, _e29, _e30, _e31, _e32, _e33, _e34, _e35, _e36, _e37, _e38, _e39);
}
