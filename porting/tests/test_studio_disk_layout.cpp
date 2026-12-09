#include "studio.h"
#include <stdio.h>
#include <stddef.h>
static_assert(sizeof(mstudiomodel_t)==148,"MDL model disk layout changed");
static_assert(sizeof(mstudiomesh_t)==116,"MDL mesh disk layout changed");
static_assert(offsetof(mstudiomodel_t,vertexdata)==108,"MDL model vertex-data offset changed");
static_assert(offsetof(mstudiomesh_t,vertexdata)==48,"MDL mesh vertex-data offset changed");
int main(){printf("pointer=%zu model=%zu mesh=%zu mesh_vertexdata=%zu header=%zu\n",sizeof(void*),sizeof(mstudiomodel_t),sizeof(mstudiomesh_t),sizeof(mstudio_meshvertexdata_t),sizeof(studiohdr_t));return 0;}
