#ifndef TERROR_TITLEDATA_HELPERS_H
#define TERROR_TITLEDATA_HELPERS_H

#include "matchmaking/iplayer.h"
#include "matchmaking/imatchtitle.h"

// Adapt the retail L4D2 block/offset update call to the modern matchmaking
// descriptor API without changing IPlayerLocal's public vtable.
inline void TerrorUpdatePlayerTitleData( IPlayerLocal *player, int block, const void *value, int offset, int bytes )
{
	if ( !player || !value || offset < 0 || bytes <= 0 )
		return;
	TitleDataFieldsDescription_t field;
	field.m_szFieldName = "L4D2_TITLE_DATA";
	field.m_iTitleDataBlock = static_cast<TitleDataFieldsDescription_t::DataBlock_t>( block );
	field.m_eDataType = bytes == 1 ? TitleDataFieldsDescription_t::DT_uint8 :
	                    bytes == 2 ? TitleDataFieldsDescription_t::DT_uint16 :
	                    bytes == 4 ? TitleDataFieldsDescription_t::DT_uint32 :
	                    bytes == 8 ? TitleDataFieldsDescription_t::DT_uint64 : TitleDataFieldsDescription_t::DT_0;
	field.m_numBytesOffset = offset;
	player->UpdatePlayerTitleData( &field, value, bytes );
}

#endif
