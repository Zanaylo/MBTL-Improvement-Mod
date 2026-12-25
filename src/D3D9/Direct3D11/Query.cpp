#include "D3D9/Direct3D11/Query.h"

#include <algorithm>
#include <cstring>

namespace Device11 {

bool Query::Supports(D3DQUERYTYPE type)
{
	return type == D3DQUERYTYPE_EVENT || type == D3DQUERYTYPE_OCCLUSION;
}

Query::Query(IDirect3DDevice9* device, const Gpu& gpu, D3DQUERYTYPE type)
	: m_device(device)
	, m_gpu(gpu)
	, m_type(type)
{
	const D3D11_QUERY_DESC desc = { type == D3DQUERYTYPE_EVENT ? D3D11_QUERY_EVENT : D3D11_QUERY_OCCLUSION, 0 };
	gpu.device->CreateQuery(&desc, m_query.Out());
}

HRESULT Query::QueryInterface(REFIID id, void** out)
{
	return AnswerInterface<IDirect3DQuery9>(this, id == __uuidof(IUnknown) || id == __uuidof(IDirect3DQuery9), out);
}

HRESULT Query::Issue(DWORD flags)
{
	if (!m_query)
		return D3DERR_INVALIDCALL;

	if ((flags & D3DISSUE_BEGIN) != 0 && m_type == D3DQUERYTYPE_OCCLUSION)
		m_gpu.context->Begin(m_query.Get());

	if ((flags & D3DISSUE_END) != 0)
		m_gpu.context->End(m_query.Get());

	return D3D_OK;
}

HRESULT Query::GetData(void* data, DWORD size, DWORD flags)
{
	if (!m_query)
		return D3DERR_INVALIDCALL;

	UINT64 answer = 0;
	const UINT expected = m_type == D3DQUERYTYPE_EVENT ? sizeof(BOOL) : sizeof(UINT64);
	const HRESULT result = m_gpu.context->GetData(m_query.Get(), &answer, expected,
		(flags & D3DGETDATA_FLUSH) != 0 ? 0 : D3D11_ASYNC_GETDATA_DONOTFLUSH);

	if (result != S_OK)
		return result;

	const DWORD shown = static_cast<DWORD>(answer);

	if (data != nullptr)
		std::memcpy(data, &shown, (std::min)(size, static_cast<DWORD>(sizeof(shown))));

	return S_OK;
}

}
