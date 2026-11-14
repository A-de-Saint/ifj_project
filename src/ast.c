/**
 * @file ast.c
 * @authors TBD
 * @brief AST functions implementation
 * @date 2026-11-11
 */

#include "ast.h"
#include <stdlib.h>

#define CLASS_IDS_VECTOR_START_CAPACITY 2

semantic_datatype_t *ast_type_create()
{
    semantic_datatype_t *new_datatype = malloc(sizeof(semantic_datatype_t));
    if (new_datatype == NULL)
        return NULL;
    new_datatype->class_types_count       = 0;
    new_datatype->base_type               = DT_EMPTY;
    new_datatype->class_types.class_types = NULL;
    return new_datatype;
}

bool ast_type_add_class_id(semantic_datatype_t *type, char *class_id)
{
    // if no classes yet, no malloc done
    if (type->class_types_count == 0)
    {
        if (!vector_init(&type->class_types.class_ids, sizeof(char *), CLASS_IDS_VECTOR_START_CAPACITY))
            return false;
    }

    // attempt to add using the inline function
    bool res = class_ids_vector_add(type->class_types.class_ids, class_id);
    if (res)
        type->class_types_count++;
    return res;
}

void ast_type_add_base_type(semantic_datatype_t *type, datatype_t base_type)
{
    type->base_type = DT_COMBINE_TYPES(type->base_type, base_type);
}

char * string_pointer_provider(token_t*Token)
{
    return Token->value.identifier.data;
}

void ast_append_node(node_AST_t **head, node_AST_t *new_node)
{
    if (head == NULL || new_node == NULL)
        return;

    while (*head != NULL)
    {
        head = &((*head)->next);
    }

    *head = new_node;
}

