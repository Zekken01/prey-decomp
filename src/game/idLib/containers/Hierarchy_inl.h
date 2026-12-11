// MACPORT: split out of Hierarchy.h; see the note there. Code is unchanged.
#ifndef __HIERARCHY_INL_H__
#define __HIERARCHY_INL_H__

/*
================
idHierarchy<type>::GetPriorSiblingNode

Returns NULL if no parent, or if it is the first child.
================
*/
template< class type >
idHierarchy<type> *idHierarchy<type>::GetPriorSiblingNode( void ) const {
	if ( !parent || ( parent->child == this ) ) {
		return NULL;
	}

	idHierarchy<type> *prev;
	idHierarchy<type> *node;

	node = parent->child;
	prev = NULL;
	while( ( node != this ) && ( node != NULL ) ) {
		prev = node;
		node = node->sibling;
	}

#ifndef MACOS_X	// MACOS_X: the Mac build has no check for a node missing from its parent
	if ( node != this ) {
		idLib::common->Error( "idHierarchy::GetPriorSibling: could not find node in parent's list of children" );
	}
#endif

	return prev;
}

#endif /* !__HIERARCHY_INL_H__ */
