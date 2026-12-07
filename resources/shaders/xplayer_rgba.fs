#version 330 core
in lowp vec2 xplayer_TexCoord0;
out vec4 xplayer_FragData;
uniform sampler2D xplayer_TextureY;
void main()
{
    xplayer_FragData = texture(xplayer_TextureY, xplayer_TexCoord0);
}