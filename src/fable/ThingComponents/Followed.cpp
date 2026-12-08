#include "../../core.h"
#include "Followed.h"
#include "../Pointer.h"

CTCFollowed* CTCFollowed::Alloc(CThing* thing)
{
	return CallMethodAndReturn<CTCFollowed*, 0x4D5245, CThing*>(thing);
}

void CTCFollowed::AddFollower(CThing* follower,bool is_ai_follower)
{
	CallMethod<0x6D50C0, CTCFollowed*, CThing*, bool>(this, follower, is_ai_follower);
}

void CTCFollowed::RemoveFollower(CThing* thing)
{
	CallMethod<0x6D5180, CTCFollowed*, CThing*>(this, thing);
}

std::vector<CThing*> CTCFollowed::GetFollowers()
{
	// a list of weak pointers at +0xC
	struct Node { Node* next; Node* prev; CIntelligentPointer pointer; };
	Node* head = *reinterpret_cast<Node**>(reinterpret_cast<char*>(this) + 0xC);
	std::vector<CThing*> result;
	for (Node* node = head->next; node != head; node = node->next)
		if (CThing* thing = *node->pointer)
			result.push_back(thing);
	return result;
}

void CTCFollowed::AddEmoteIcon(CThing* thing)
{
	CallMethod<0x6D4FD0, CTCFollowed*, CThing*>(this, thing);
}

void CTCFollowed::RemoveEmoteIcon(CThing* thing)
{
	CallMethod<0x6D5050, CTCFollowed*, CThing*>(this, thing);
}
