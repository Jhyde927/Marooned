#version 330

layout(location = 0) in vec3 vertexPosition;
layout(location = 1) in vec2 vertexTexCoord;
layout(location = 2) in vec3 vertexNormal;
layout(location = 3) in vec4 vertexColor;

// Match the debug shader.
// mat4 consumes 6, 7, 8, 9.
layout(location = 6) in mat4 instanceTransform;

uniform mat4 mvp;

out vec2 vUV;
out vec3 vWorldPos;
out vec4 vColor;
out vec3 vNormal;

void main()
{
    vec4 world = instanceTransform * vec4(vertexPosition, 1.0);

    vWorldPos = world.xyz;
    vColor = vertexColor;
    vNormal = normalize(mat3(instanceTransform) * vertexNormal);

    // Ceiling tiles
    if (vNormal.y < -0.99)
    {
        vUV = world.xz / 400.0;
        
    }
    else
    {
        vUV = vertexTexCoord;
    }

    gl_Position = mvp * world;
}

// void main()
// {
//     vec4 world = instanceTransform * vec4(vertexPosition, 1.0);

//     vWorldPos = world.xyz;
//     vUV       = vertexTexCoord;
//     vColor    = vertexColor;
//     vNormal   = normalize(mat3(instanceTransform) * vertexNormal);

//     gl_Position = mvp * instanceTransform * vec4(vertexPosition, 1.0);
// }