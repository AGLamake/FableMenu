#ifndef __MEMORYMGR
#define __MEMORYMGR

// Switches:
// _MEMORY_NO_CRT - don't include anything "complex" like ScopedUnprotect or memset
// _MEMORY_DECLS_ONLY - don't include anything but macroes

#define WRAPPER __declspec(naked)
#define DEPRECATED __declspec(deprecated)
#define EAXJMP(a) { _asm mov eax, a _asm jmp eax }
#define VARJMP(a) { _asm jmp a }
#define WRAPARG(a) ((int)a)

#define NOVMT __declspec(novtable)
#define SETVMT(a) *((uintptr_t*)this) = (uintptr_t)a

#ifndef _MEMORY_DECLS_ONLY

#define WIN32_LEAN_AND_MEAN
#include <Windows.h>

#include <cstdint>
#include <cassert>

#ifndef _MEMORY_NO_CRT
#include <initializer_list>
#include <iterator>
#endif

enum
{
	PATCH_CALL,
	PATCH_JUMP
};

template<typename AT>
inline AT DynBaseAddress(AT address)
{
#ifdef _WIN64
	return (ptrdiff_t)GetModuleHandle(nullptr) - 0x140000000 + address;
#else
	return (ptrdiff_t)GetModuleHandle(nullptr) - 0x400000 + address;
#endif
}

namespace Memory
{
	template<typename T, typename AT>
	inline void		Patch(AT address, T value)
	{*(T*)address = value; }

#ifndef _MEMORY_NO_CRT
	template<typename AT>
	inline void		Patch(AT address, std::initializer_list<uint8_t> list )
	{
		uint8_t* addr = reinterpret_cast<uint8_t*>(address);
		std::copy( list.begin(), list.end(), addr );
	}
#endif

	template<typename AT>
	inline void		Nop(AT address, size_t count)
#ifndef _MEMORY_NO_CRT
	{ memset((void*)address, 0x90, count); }
#else
	{ do {
		*(uint8_t*)address++ = 0x90;
	} while ( --count != 0 ); }
#endif

	template<typename Var, typename AT>
	inline void		WriteOffsetValue(AT address, Var var)
	{
		intptr_t dstAddr = (intptr_t)address;
		intptr_t srcAddr;
		memcpy( &srcAddr, std::addressof(var), sizeof(srcAddr) );
		*(int32_t*)dstAddr = static_cast<int32_t>(srcAddr - dstAddr - 4);
	}

	template<typename Var, typename AT>
	inline void		ReadOffsetValue(AT address, Var& var)
	{
		intptr_t srcAddr = (intptr_t)address;
		intptr_t dstAddr = srcAddr + 4 + *(int32_t*)srcAddr;
		var = {};
		memcpy( std::addressof(var), &dstAddr, sizeof(dstAddr) );
	}

	template<typename AT, typename Func>
	inline bool		InjectHook(AT address, Func hook)
	{
		// only a call or a jump has the offset there
		const uint8_t opcode = *(uint8_t*)address;
		if ( opcode != 0xE8 && opcode != 0xE9 )
			return false;
		WriteOffsetValue( (intptr_t)address + 1, hook );
		return true;
	}

	template<typename AT, typename Func>
	inline bool		InjectHook(AT address, Func hook, unsigned int nType)
	{
		*(uint8_t*)address = nType == PATCH_JUMP ? 0xE9 : 0xE8;
		return InjectHook(address, hook);
	}

	template<typename Func, typename AT>
	inline void		ReadCall(AT address, Func& func)
	{
		ReadOffsetValue( (intptr_t)address+1, func );
	}

	template<typename AT>
	inline void*	ReadCallFrom(AT address, ptrdiff_t offset = 0)
	{
		uintptr_t addr;
		ReadCall( address, addr );
		return reinterpret_cast<void*>( addr + offset );
	}

#ifndef _MEMORY_NO_CRT
	inline bool MemEquals(uintptr_t address, std::initializer_list<uint8_t> val)
	{
		const uint8_t* mem = reinterpret_cast<const uint8_t*>(address);
		return std::equal( val.begin(), val.end(), mem );
	}
#endif

	template<typename AT>
	inline AT Verify(AT address, uintptr_t expected)
	{
		assert( uintptr_t(address) == expected );
		return uintptr_t(address) == expected ? address : AT{};
	}

	namespace DynBase
	{
		template<typename T, typename AT>
		inline void		Patch(AT address, T value)
		{
			Memory::Patch(DynBaseAddress(address), value);
		}

#ifndef _MEMORY_NO_CRT
		template<typename AT>
		inline void		Patch(AT address, std::initializer_list<uint8_t> list )
		{
			Memory::Patch(DynBaseAddress(address), std::move(list));
		}
#endif

		template<typename AT>
		inline void		Nop(AT address, size_t count)
		{
			Memory::Nop(DynBaseAddress(address), count);
		}

		template<typename Var, typename AT>
		inline void		WriteOffsetValue(AT address, Var var)
		{
			Memory::WriteOffsetValue(DynBaseAddress(address), var);
		}

		template<typename Var, typename AT>
		inline void		ReadOffsetValue(AT address, Var& var)
		{
			Memory::ReadOffsetValue(DynBaseAddress(address), var);
		}

		template<typename AT, typename HT>
		inline bool		InjectHook(AT address, HT hook)
		{
			return Memory::InjectHook(DynBaseAddress(address), hook);
		}

		template<typename AT, typename HT>
		inline bool		InjectHook(AT address, HT hook, unsigned int nType)
		{
			return Memory::InjectHook(DynBaseAddress(address), hook, nType);
		}

		template<typename Func, typename AT>
		inline void		ReadCall(AT address, Func& func)
		{
			Memory::ReadCall(DynBaseAddress(address), func);
		}

		template<typename AT>
		inline void*	ReadCallFrom(AT address, ptrdiff_t offset = 0)
		{
			return Memory::ReadCallFrom(DynBaseAddress(address), offset);
		}

#ifndef _MEMORY_NO_CRT
		inline bool MemEquals(uintptr_t address, std::initializer_list<uint8_t> val)
		{
			return Memory::MemEquals(DynBaseAddress(address), std::move(val));
		}

		template<typename AT>
		inline AT Verify(AT address, uintptr_t expected)
		{
			return Memory::Verify(address, DynBaseAddress(expected));
		}
#endif
	};

	namespace VP
	{
		// Makes the bytes writable while it lives. The old protection is put back
		// only if it was really changed.
		class Unlock
		{
		public:
			Unlock( void* address, size_t size )
				: m_address( address ), m_size( size ),
				m_unlocked( VirtualProtect( address, size, PAGE_EXECUTE_READWRITE, &m_protect ) != FALSE )
			{
			}

			~Unlock()
			{
				if ( !m_unlocked )
					return;
				DWORD		dwProtect;
				VirtualProtect( m_address, m_size, m_protect, &dwProtect );
				FlushInstructionCache( GetCurrentProcess(), m_address, m_size );
			}

			Unlock( const Unlock& ) = delete;
			Unlock& operator=( const Unlock& ) = delete;

			explicit operator bool() const { return m_unlocked; }

		private:
			void*		m_address;
			size_t		m_size;
			DWORD		m_protect = 0;
			bool		m_unlocked;
		};

		// All of these return false if nothing was written

		template<typename T, typename AT>
		inline bool		Patch(AT address, T value)
		{
			Unlock unlock( (void*)address, sizeof(T) );
			if ( !unlock )
				return false;
			Memory::Patch( address, value );
			return true;
		}

#ifndef _MEMORY_NO_CRT
		template<typename AT>
		inline bool		Patch(AT address, std::initializer_list<uint8_t> list )
		{
			Unlock unlock( (void*)address, list.size() );
			if ( !unlock )
				return false;
			Memory::Patch(address, std::move(list));
			return true;
		}
#endif

		template<typename AT>
		inline bool		Nop(AT address, size_t count)
		{
			Unlock unlock( (void*)address, count );
			if ( !unlock )
				return false;
			Memory::Nop( address, count );
			return true;
		}

		template<typename Var, typename AT>
		inline bool		WriteOffsetValue(AT address, Var var)
		{
			Unlock unlock( (void*)address, 4 );
			if ( !unlock )
				return false;
			Memory::WriteOffsetValue(address, var);
			return true;
		}

		template<typename Var, typename AT>
		inline void		ReadOffsetValue(AT address, Var& var)
		{
			Memory::ReadOffsetValue(address, var);
		}

		template<typename AT, typename HT>
		inline bool		InjectHook(AT address, HT hook)
		{
			Unlock unlock( (void*)((DWORD_PTR)address + 1), 4 );
			if ( !unlock )
				return false;
			return Memory::InjectHook( address, hook );
		}

		template<typename AT, typename HT>
		inline bool		InjectHook(AT address, HT hook, unsigned int nType)
		{
			Unlock unlock( (void*)address, 5 );
			if ( !unlock )
				return false;
			return Memory::InjectHook( address, hook, nType );
		}

		template<typename Func, typename AT>
		inline void		ReadCall(AT address, Func& func)
		{
			Memory::ReadCall(address, func);
		}

		template<typename AT>
		inline void*	ReadCallFrom(AT address, ptrdiff_t offset = 0)
		{
			return Memory::ReadCallFrom(address, offset);
		}

#ifndef _MEMORY_NO_CRT
		inline bool MemEquals(uintptr_t address, std::initializer_list<uint8_t> val)
		{
			return Memory::MemEquals(address, std::move(val));
		}
#endif

		template<typename AT>
		inline AT Verify(AT address, uintptr_t expected)
		{
			return Memory::Verify(address, expected);
		}

		namespace DynBase
		{
			template<typename T, typename AT>
			inline bool		Patch(AT address, T value)
			{
				return VP::Patch(DynBaseAddress(address), value);
			}

#ifndef _MEMORY_NO_CRT
			template<typename AT>
			inline bool		Patch(AT address, std::initializer_list<uint8_t> list )
			{
				return VP::Patch(DynBaseAddress(address), std::move(list));
			}
#endif

			template<typename AT>
			inline bool		Nop(AT address, size_t count)
			{
				return VP::Nop(DynBaseAddress(address), count);
			}

			template<typename Var, typename AT>
			inline bool		WriteOffsetValue(AT address, Var var)
			{
				return VP::WriteOffsetValue(DynBaseAddress(address), var);
			}

			template<typename Var, typename AT>
			inline void		ReadOffsetValue(AT address, Var& var)
			{
				VP::ReadOffsetValue(DynBaseAddress(address), var);
			}

			template<typename AT, typename HT>
			inline bool		InjectHook(AT address, HT hook)
			{
				return VP::InjectHook(DynBaseAddress(address), hook);
			}

			template<typename AT, typename HT>
			inline bool		InjectHook(AT address, HT hook, unsigned int nType)
			{
				return VP::InjectHook(DynBaseAddress(address), hook, nType);
			}

			template<typename Func, typename AT>
			inline void		ReadCall(AT address, Func& func)
			{
				Memory::ReadCall(DynBaseAddress(address), func);
			}

			template<typename AT>
			inline void*	ReadCallFrom(AT address, ptrdiff_t offset = 0)
			{
				return Memory::ReadCallFrom(DynBaseAddress(address), offset);
			}

#ifndef _MEMORY_NO_CRT
			inline bool MemEquals(uintptr_t address, std::initializer_list<uint8_t> val)
			{
				return Memory::MemEquals(DynBaseAddress(address), std::move(val));
			}
#endif

			template<typename AT>
			inline AT Verify(AT address, uintptr_t expected)
			{
				return Memory::Verify(address, DynBaseAddress(expected));
			}

		};
	};
};

#ifndef _MEMORY_NO_CRT

#include <forward_list>
#include <tuple>
#include <memory>

namespace ScopedUnprotect
{
	class Unprotect
	{
	public:
		~Unprotect()
		{
			for ( auto& it : m_queriedProtects )
			{
				DWORD dwOldProtect;
				VirtualProtect( std::get<0>(it), std::get<1>(it), std::get<2>(it), &dwOldProtect );
			}
		}

	protected:
		Unprotect() = default;

		void UnprotectRange( DWORD_PTR BaseAddress, SIZE_T Size )
		{
			SIZE_T QueriedSize = 0;
			while ( QueriedSize < Size )
			{
				MEMORY_BASIC_INFORMATION MemoryInf;
				DWORD dwOldProtect;

				if ( VirtualQuery( (LPCVOID)(BaseAddress + QueriedSize), &MemoryInf, sizeof(MemoryInf) ) == 0 )
					break;
				if ( MemoryInf.State == MEM_COMMIT && (MemoryInf.Type & MEM_IMAGE) != 0 &&
					(MemoryInf.Protect & (PAGE_EXECUTE_READWRITE|PAGE_EXECUTE_WRITECOPY|PAGE_READWRITE|PAGE_WRITECOPY)) == 0 )
				{
					const bool wasExecutable = (MemoryInf.Protect & (PAGE_EXECUTE|PAGE_EXECUTE_READ)) != 0;
					if ( VirtualProtect( MemoryInf.BaseAddress, MemoryInf.RegionSize, wasExecutable ? PAGE_EXECUTE_READWRITE : PAGE_READWRITE, &dwOldProtect ) )
						m_queriedProtects.emplace_front( MemoryInf.BaseAddress, MemoryInf.RegionSize, MemoryInf.Protect );
				}
				QueriedSize += MemoryInf.RegionSize;
			}
		}

	private:
		std::forward_list< std::tuple< LPVOID, SIZE_T, DWORD > >	m_queriedProtects;
	};

	class Section : public Unprotect
	{
	public:
		Section( HINSTANCE hInstance, const char* name )
		{
			PIMAGE_NT_HEADERS		ntHeader = (PIMAGE_NT_HEADERS)((DWORD_PTR)hInstance + ((PIMAGE_DOS_HEADER)hInstance)->e_lfanew);
			PIMAGE_SECTION_HEADER	pSection = IMAGE_FIRST_SECTION(ntHeader);

			for ( SIZE_T i = 0, j = ntHeader->FileHeader.NumberOfSections; i < j; ++i, ++pSection )
			{
				if ( strncmp( (const char*)pSection->Name, name, IMAGE_SIZEOF_SHORT_NAME ) == 0 )
				{
					const DWORD_PTR VirtualAddress = (DWORD_PTR)hInstance + pSection->VirtualAddress;
					const SIZE_T VirtualSize = pSection->Misc.VirtualSize;
					UnprotectRange( VirtualAddress, VirtualSize );

					m_locatedSection = true;
					break;
				}
			}
		};

		bool	SectionLocated() const { return m_locatedSection; }

	private:
		bool	m_locatedSection = false;
	};

	class FullModule : public Unprotect
	{
	public:
		FullModule( HINSTANCE hInstance )
		{
			PIMAGE_NT_HEADERS		ntHeader = (PIMAGE_NT_HEADERS)((DWORD_PTR)hInstance + ((PIMAGE_DOS_HEADER)hInstance)->e_lfanew);
			UnprotectRange( (DWORD_PTR)hInstance, ntHeader->OptionalHeader.SizeOfImage );
		}
	};

	inline std::unique_ptr<Unprotect> UnprotectSectionOrFullModule( HINSTANCE hInstance, const char* name )
	{
		std::unique_ptr<Section> section = std::make_unique<Section>( hInstance, name );
		if ( !section->SectionLocated() )
		{
			return std::make_unique<FullModule>( hInstance );
		}
		return section;
	}
};

#endif

#endif

#endif