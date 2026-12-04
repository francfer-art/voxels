#pragma once
#include "types.h"

// Construye (o reconstruye) las mallas de bloques sólidos y de agua de un chunk
void buildChunkMesh(Chunk* chunk);
void freeChunkMesh(Chunk* chunk);

// Configura los atributos de vértice del VAO/VBO enlazados (formato Vertex)
void setupVertexAttribs(void);

// Sube un array de vértices (quads de 4 en 4) a un VAO/VBO (los crea si hace falta)
void uploadVertices(GLuint* vao, GLuint* vbo, const Vertex* verts, int count);

// Dibuja `vertexCount` vértices de un VAO como quads indexados
void drawQuads(GLuint vao, int vertexCount);

// Dibuja solo las caras sólidas de un chunk que pueden mirar hacia la cámara
void drawChunkSolid(const Chunk* c, Vec3 eye);

void freeQuadIndices(void);
