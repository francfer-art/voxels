#pragma once
#include "types.h"

// Builds (or rebuilds) a chunk's solid, cut-out, plant and water meshes
void buildChunkMesh(Chunk* chunk);
void freeChunkMesh(Chunk* chunk);

// Sets up the vertex attributes of the bound VAO/VBO (Vertex layout)
void setupVertexAttribs(void);

// Uploads a vertex array (quads, 4 vertices each) to a VAO/VBO (creating them if needed)
void uploadVertices(GLuint* vao, GLuint* vbo, const Vertex* verts, int count);

// Draws `vertexCount` vertices of a VAO as indexed quads
void drawQuads(GLuint vao, int vertexCount);

// Draws only the solid faces of a chunk that can face the camera
void drawChunkSolid(const Chunk* c, Vec3 eye);

void freeQuadIndices(void);
