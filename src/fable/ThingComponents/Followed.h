#pragma once
#include "../FCore.h"
#include <vector>

class CThing;

class CTCFollowed {
public:
	char pad[0x18];
	std::list<CThing*>* m_lAiFollowers;
	CTCFollowed* Alloc(CThing* thing);
	void AddFollower(CThing* follower,bool is_ai_follower);
	void RemoveFollower(CThing* follower);
	std::vector<CThing*> GetFollowers();
	void AddEmoteIcon(CThing* thing);
	void RemoveEmoteIcon(CThing* thing);
};