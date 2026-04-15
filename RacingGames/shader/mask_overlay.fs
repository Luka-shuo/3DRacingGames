#version 330 core
out vec4 FragColor;

in vec2 TexCoords;

uniform sampler2D maskTex;    // 绑定到 GL_TEXTURE10
uniform float overlayAlpha;   // 0..1
uniform vec2 uvOffset;        // 添加到 UV
uniform vec2 uvScale;         // 缩放 UV
uniform float uvRotationDeg;  // 角度

// 旋转 + 缩放 + 偏移的辅助（以 UV 中心 (0.5,0.5) 为中心旋转）
vec2 transformUV(vec2 uv) {
    // move to center
    vec2 c = vec2(0.5, 0.5);
    vec2 p = (uv - c);
    // scale
    p *= uvScale;
    // rotate
    float rad = radians(uvRotationDeg);
    float s = sin(rad);
    float coss = cos(rad);
    mat2 R = mat2(coss, -s, s, coss);
    p = R * p;
    // move back and add offset
    return p + c + uvOffset;
}

void main()
{
    vec2 u = transformUV(TexCoords);
    // sample mask (use alpha if present, else red channel)
    vec4 m = texture(maskTex, u);
    float maskVal = (texture(maskTex, u).a > 0.0) ? m.a : m.r;
    // thresholding already done in CPU sampling for logic; here we just visualize
    float a = maskVal * overlayAlpha;
    // red overlay for visibility
    vec3 overlayCol = vec3(1.0, 0.0, 0.0);
    if (a <= 0.001) discard; // fully transparent -> don't draw (helps performance)
    FragColor = vec4(overlayCol, a);
}