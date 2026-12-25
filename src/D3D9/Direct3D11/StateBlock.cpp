#include "D3D9/Direct3D11/StateBlock.h"

#include "D3D9/Direct3D11/Device.h"

namespace Device11 {

HRESULT StateBlock::QueryInterface(REFIID id, void** out)
{
	return AnswerInterface<IDirect3DStateBlock9>(this, id == __uuidof(IUnknown) || id == __uuidof(IDirect3DStateBlock9), out);
}

HRESULT StateBlock::GetDevice(IDirect3DDevice9** device)
{
	return GiveDevice(static_cast<IDirect3DDevice9*>(m_device), device);
}

HRESULT StateBlock::Capture()
{
	CopyState(m_mask, m_device->State(), m_state);
	return D3D_OK;
}

HRESULT StateBlock::Apply()
{
	CopyState(m_mask, m_state, m_device->State());
	m_device->OnStateReplaced();
	return D3D_OK;
}

}
