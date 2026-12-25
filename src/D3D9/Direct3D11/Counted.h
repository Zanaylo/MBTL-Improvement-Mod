#pragma once

#include <Windows.h>
#include <d3d9.h>

namespace Device11
{
	// Direct3D 9 keeps an object bound to the device alive after its last public Release and reports 0 for that Release;
	// RenderTargetPool recognises the last owner by that count, so bindings are counted apart from references.
	template <typename Interface>
	class Counted : public Interface
	{
	public:
		Counted() = default;
		Counted(const Counted&) = delete;
		Counted& operator=(const Counted&) = delete;
		virtual ~Counted() = default;

		ULONG TakeReference()
		{
			Hold();
			return static_cast<ULONG>(InterlockedIncrement(&m_references));
		}

		ULONG DropReference()
		{
			const LONG remaining = InterlockedDecrement(&m_references);
			Unhold();
			return remaining > 0 ? static_cast<ULONG>(remaining) : 0;
		}

		void Hold()
		{
			InterlockedIncrement(&m_holds);
		}

		void Unhold()
		{
			if (InterlockedDecrement(&m_holds) == 0)
				delete this;
		}

	private:
		volatile LONG m_references = 1;
		volatile LONG m_holds = 1;
	};

	template <typename T>
	class Bound
	{
	public:
		Bound() = default;
		Bound(const Bound& other) { Set(other.m_object); }
		~Bound() { Set(nullptr); }

		Bound& operator=(const Bound& other)
		{
			Set(other.m_object);
			return *this;
		}

		bool Set(T* object)
		{
			if (object == m_object)
				return false;

			if (object != nullptr)
				object->Hold();

			T* const previous = m_object;
			m_object = object;

			if (previous != nullptr)
				previous->Unhold();

			return true;
		}

		T* Get() const { return m_object; }
		T* operator->() const { return m_object; }
		explicit operator bool() const { return m_object != nullptr; }

	private:
		T* m_object = nullptr;
	};

	template <typename T>
	HRESULT AnswerInterface(T* object, bool known, void** out)
	{
		if (out == nullptr)
			return E_POINTER;

		*out = known ? object : nullptr;

		if (!known)
			return E_NOINTERFACE;

		object->AddRef();
		return S_OK;
	}

	template <typename Device, typename Interface>
	HRESULT GiveDevice(Device* device, Interface** out)
	{
		if (out == nullptr)
			return D3DERR_INVALIDCALL;

		device->AddRef();
		*out = device;
		return D3D_OK;
	}
}
