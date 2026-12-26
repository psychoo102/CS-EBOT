#include "../../include/core.h"
ConVar ebot_kill_breakables("ebot_kill_breakables", "0");
ConVar ebot_zombie_sandbag_distance("ebot_zombie_sandbag_distance", "400"); // 0 = only bags in the way

// A zombie breaks the sandbags it sees first, the humans come later. A human closer than the bag and within reach
// of the claws goes first.
bool Bot::AttackSandbag(void)
{
	const float limit = ebot_zombie_sandbag_distance.GetFloat();
	const float time = engine->GetTime();
	if (limit <= 0.0f || m_sandbagTime > time || !IsOnFloor())
		return false;

	edict_t* best = nullptr;
	float bestDistance = limit;
	Vector bestOrigin;
	edict_t* bag = nullptr;
	while (!FNullEnt(bag = FIND_ENTITY_BY_CLASSNAME(bag, "zm_sandbag")))
	{
		if (bag == m_ignoreEntity || bag->v.health <= 0.0f || bag->v.takedamage == DAMAGE_NO)
			continue;

		const Vector origin = GetBoxOrigin(bag);
		const float distance = (origin - pev->origin).GetLength();
		if (distance >= bestDistance || cabsf(origin.z - pev->origin.z) > 60.0f)
			continue;

		// the way there has to be free (other players do not count)
		TraceResult tr;
		TraceHull(pev->origin, Vector(origin.x, origin.y, pev->origin.z), TraceIgnore::Monsters, head_hull, GetEntity(), &tr);
		if (tr.flFraction < 1.0f && tr.pHit != bag)
			continue;

		best = bag;
		bestDistance = distance;
		bestOrigin = origin;
	}

	if (!best)
		return false;

	if (m_hasEnemiesNear && IsAlive(m_nearestEnemy))
	{
		const float enemyDistance = (m_nearestEnemy->v.origin - pev->origin).GetLength();
		if (enemyDistance < 80.0f && enemyDistance < bestDistance)
			return false;
	}

	// a bag that cannot be broken in that time is left alone for a while (DestroyBreakableEnd clears it on success)
	m_sandbagTime = time + 25.0f;
	m_breakableEntity = best;
	m_breakableOrigin = bestOrigin;
	SetProcess(Process::DestroyBreakable, "breaking a sandbag", false, time + 15.0f);
	return true;
}

void Bot::DestroyBreakableStart(void)
{
	SelectBestWeapon();
}

void Bot::DestroyBreakableUpdate(void)
{
	if (!DestroyBreakableReq())
	{
		FinishCurrentProcess("sucsessfully destroyed a breakable");
		return;
	}

	if (ebot_kill_breakables.GetBool())
		m_breakableEntity->v.health = -1.0f;

	LookAt(m_breakableOrigin);
	if (pev->origin.z > m_breakableOrigin.z)
		m_duckTime = engine->GetTime() + 1.0f;
	else if (!IsVisible(m_breakableOrigin, GetEntity()))
		m_duckTime = engine->GetTime() + 1.0f;

	if (!m_isZombieBot && m_currentWeapon != Weapon::Knife)
		FireWeapon((pev->origin - m_breakableOrigin).GetLengthSquared());
	else
	{
		MoveTo(m_breakableOrigin, true);
		SelectBestWeapon();
		m_buttons |= IN_ATTACK;
	}

	IgnoreCollisionShortly();
	m_pauseTime = engine->GetTime() + crandomfloat(2.0f, 7.0f);
}

void Bot::DestroyBreakableEnd(void)
{
	if (!FNullEnt(m_breakableEntity) && m_breakableEntity->v.health > 0.0f)
		m_ignoreEntity = m_breakableEntity;
	else
		m_sandbagTime = 0.0f;

	m_breakableEntity = nullptr;
}

bool Bot::DestroyBreakableReq(void)
{
	if (FNullEnt(m_breakableEntity))
		return false;

	if (m_breakableEntity->v.health <= 0.0f)
		return false;

	if (m_breakableEntity->v.takedamage == DAMAGE_NO)
		return false;

	if (m_ignoreEntity == m_breakableEntity)
		return false;

	return true;
}