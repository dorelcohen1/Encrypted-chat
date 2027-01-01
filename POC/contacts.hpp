#pragma once

#include <vector>
#include <string>
#include <map>
#include <mutex>
#include <cstdint>
#include <cstddef>
#include <sstream>
#include <iomanip>
#include "hard_numbers.hpp"
#include "logger.hpp"

// Raw byte container for asymmetric public and private keys
using KeyBytes = std::vector<uint8_t>;

// Represents a single peer stored in RAM (1-to-1 with DB contacts table)
struct Contact
{
    Contact();

    KeyBytes public_key;
    std::string name;
    bool is_saved;
    std::string last_ip;
    int last_port;
    std::string last_seen;
};

// Represents the local user's own permanent (per-run) identity key pair
struct LocalIdentity
{
    LocalIdentity();

    KeyBytes public_key;
    KeyBytes private_key;
    bool is_initialized;
};

// Thread-safe in-memory registry for local identity and peer contacts
class ContactBook
{
public:
    // Singleton accessor shared safely across threads and sessions
    static ContactBook& get();

    // Prevent copying or moving to protect mutex and single RAM state
    ContactBook(const ContactBook&) = delete;
    ContactBook& operator=(const ContactBook&) = delete;

    // Stores or replaces the local user's own public/private key pair
    void set_local_identity(const KeyBytes& public_key, const KeyBytes& private_key);

    // Returns true if the local user already has an initialized identity
    bool has_local_identity() const;

    // Returns a copy of the local user's public key
    KeyBytes get_local_public_key() const;

    // Returns a copy of the local user's private key
    KeyBytes get_local_private_key() const;

    // Clears the local user's identity from RAM
    void clear_local_identity();

    // Adds a new peer or updates existing fields without overwriting saved names
    bool add_or_update_contact(const KeyBytes& public_key, const std::string& name = "", bool is_saved = false, const std::string& last_ip = "", int last_port = 0, const std::string& last_seen = "");

    // Assigns or updates a contact's nickname and marks saved state
    bool set_contact_name(const KeyBytes& public_key, const std::string& name, bool mark_saved = true);

    // Removes a peer contact by public key
    bool remove_contact(const KeyBytes& public_key);

    // Checks whether a peer's public key already exists in the contact book
    bool has_contact(const KeyBytes& public_key) const;

    // Copies a peer's contact record if found
    bool get_contact(const KeyBytes& public_key, Contact& out_contact) const;

    // Returns the saved nickname if present, or a short label derived from the key
    std::string get_display_name(const KeyBytes& public_key) const;

    // Exports all contacts for future database serialization
    std::vector<Contact> get_all_contacts() const;

    // Imports contacts from a future database load
    void load_contacts(const std::vector<Contact>& contacts);

    // Returns total number of contacts currently in RAM
    std::size_t contact_count() const;

    // Clears all peer contacts from RAM
    void clear_contacts();

private:
    ContactBook();

    // Formats a short readable fallback label without storing hex in RAM
    std::string format_unsaved_label(const KeyBytes& public_key) const;

    mutable std::mutex m_contactsMutex;
    LocalIdentity m_localIdentity;
    std::map<KeyBytes, Contact> m_contacts;
};

// --struct and singleton constructor implementations-- //

Contact::Contact() : public_key(), name(""), is_saved(false), last_ip(""), last_port(0), last_seen("")
{
    // Initialize empty unsaved contact record
}

LocalIdentity::LocalIdentity() : public_key(), private_key(), is_initialized(false)
{
    // Initialize unpopulated local identity
}

ContactBook::ContactBook() : m_localIdentity(), m_contacts()
{
    // Start with empty identity and empty contact map
}

ContactBook& ContactBook::get()
{
    // Thread-safe Meyer's singleton
    static ContactBook instance;
    return instance;
}

// --local identity methods-- //

void ContactBook::set_local_identity(const KeyBytes& public_key, const KeyBytes& private_key)
{
    std::lock_guard<std::mutex> lock(m_contactsMutex);

    // Reject empty key buffers before updating local identity
    if (public_key.empty() || private_key.empty())
    {
        Logger::get().log(LogLevel::WARN, "Attempted to store an empty local identity key.");
        return;
    }

    // Save keys in RAM and mark identity ready
    m_localIdentity.public_key = public_key;
    m_localIdentity.private_key = private_key;
    m_localIdentity.is_initialized = true;
}

bool ContactBook::has_local_identity() const
{
    std::lock_guard<std::mutex> lock(m_contactsMutex);
    return m_localIdentity.is_initialized;
}

KeyBytes ContactBook::get_local_public_key() const
{
    std::lock_guard<std::mutex> lock(m_contactsMutex);
    return m_localIdentity.public_key;
}

KeyBytes ContactBook::get_local_private_key() const
{
    std::lock_guard<std::mutex> lock(m_contactsMutex);
    return m_localIdentity.private_key;
}

void ContactBook::clear_local_identity()
{
    std::lock_guard<std::mutex> lock(m_contactsMutex);

    // Clear key buffers from RAM
    m_localIdentity.public_key.clear();
    m_localIdentity.private_key.clear();
    m_localIdentity.is_initialized = false;
}

// --peer contact management methods-- //

bool ContactBook::add_or_update_contact(const KeyBytes& public_key, const std::string& name, bool is_saved, const std::string& last_ip, int last_port, const std::string& last_seen)
{
    std::lock_guard<std::mutex> lock(m_contactsMutex);
    std::map<KeyBytes, Contact>::iterator it;
    Contact entry;

    // Require a non-empty public key as unique identifier
    if (public_key.empty())
    {
        Logger::get().log(LogLevel::WARN, "Cannot add contact with an empty public key.");
        return false;
    }

    it = m_contacts.find(public_key);

    // Insert new contact if not already present
    if (it == m_contacts.end())
    {
        entry.public_key = public_key;
        entry.name = name;
        entry.is_saved = is_saved;
        entry.last_ip = last_ip;
        entry.last_port = last_port;
        entry.last_seen = last_seen;
        m_contacts[public_key] = entry;
        return true;
    }

    // Preserve existing saved name unless a non-empty replacement was given
    if (!name.empty())
    {
        it->second.name = name;
    }

    // Upgrade saved flag without clearing an already-saved contact
    if (is_saved)
    {
        it->second.is_saved = true;
    }

    // Update network endpoint and last_seen metadata when provided
    if (!last_ip.empty())
    {
        it->second.last_ip = last_ip;
    }

    if (last_port > 0)
    {
        it->second.last_port = last_port;
    }

    if (!last_seen.empty())
    {
        it->second.last_seen = last_seen;
    }

    return true;
}

bool ContactBook::set_contact_name(const KeyBytes& public_key, const std::string& name, bool mark_saved)
{
    std::lock_guard<std::mutex> lock(m_contactsMutex);
    std::map<KeyBytes, Contact>::iterator it;
    Contact entry;

    // Reject empty public keys
    if (public_key.empty())
    {
        return false;
    }

    it = m_contacts.find(public_key);

    // Create the contact if it does not exist yet
    if (it == m_contacts.end())
    {
        entry.public_key = public_key;
        entry.name = name;
        entry.is_saved = mark_saved;
        m_contacts[public_key] = entry;
        return true;
    }

    // Update name and saved status on existing contact
    it->second.name = name;
    it->second.is_saved = mark_saved;
    return true;
}

bool ContactBook::remove_contact(const KeyBytes& public_key)
{
    std::lock_guard<std::mutex> lock(m_contactsMutex);
    std::size_t erased_count = 0;

    // Erase entry matching the given public key
    erased_count = m_contacts.erase(public_key);
    return erased_count > 0;
}

bool ContactBook::has_contact(const KeyBytes& public_key) const
{
    std::lock_guard<std::mutex> lock(m_contactsMutex);
    return m_contacts.find(public_key) != m_contacts.end();
}

bool ContactBook::get_contact(const KeyBytes& public_key, Contact& out_contact) const
{
    std::lock_guard<std::mutex> lock(m_contactsMutex);
    std::map<KeyBytes, Contact>::const_iterator it;

    // Search for the contact by raw public key
    it = m_contacts.find(public_key);
    if (it == m_contacts.end())
    {
        return false;
    }

    out_contact = it->second;
    return true;
}

std::string ContactBook::get_display_name(const KeyBytes& public_key) const
{
    std::lock_guard<std::mutex> lock(m_contactsMutex);
    std::map<KeyBytes, Contact>::const_iterator it;

    // Return saved nickname if known and non-empty
    it = m_contacts.find(public_key);
    if (it != m_contacts.end() && !it->second.name.empty())
    {
        return it->second.name;
    }

    // Generate short readable fallback label when unsaved
    return format_unsaved_label(public_key);
}

std::vector<Contact> ContactBook::get_all_contacts() const
{
    std::lock_guard<std::mutex> lock(m_contactsMutex);
    std::vector<Contact> result;
    std::map<KeyBytes, Contact>::const_iterator it;

    // Reserve exact capacity and copy all entries with a standard loop
    result.reserve(m_contacts.size());
    for (it = m_contacts.begin(); it != m_contacts.end(); ++it)
    {
        result.push_back(it->second);
    }

    return result;
}

void ContactBook::load_contacts(const std::vector<Contact>& contacts)
{
    std::lock_guard<std::mutex> lock(m_contactsMutex);
    std::size_t i = 0;

    // Reset current RAM map before importing records from a DB
    m_contacts.clear();

    // Insert each valid contact using a standard index loop
    for (i = 0; i < contacts.size(); ++i)
    {
        if (!contacts[i].public_key.empty())
        {
            m_contacts[contacts[i].public_key] = contacts[i];
        }
    }
}

std::size_t ContactBook::contact_count() const
{
    std::lock_guard<std::mutex> lock(m_contactsMutex);
    return m_contacts.size();
}

void ContactBook::clear_contacts()
{
    std::lock_guard<std::mutex> lock(m_contactsMutex);
    m_contacts.clear();
}

// --internal helper methods-- //

std::string ContactBook::format_unsaved_label(const KeyBytes& public_key) const
{
    std::ostringstream label_stream;
    std::size_t preview_count = 0;
    std::size_t i = 0;

    // Fallback to default label if no public key was provided
    if (public_key.empty())
    {
        return DEFAULT_PEER_LABEL;
    }

    // Format up to KEY_PREVIEW_BYTE_COUNT bytes on-the-fly without storing hex in RAM
    preview_count = public_key.size();
    if (preview_count > KEY_PREVIEW_BYTE_COUNT)
    {
        preview_count = KEY_PREVIEW_BYTE_COUNT;
    }

    label_stream << UNSAVED_PEER_PREFIX;
    for (i = 0; i < preview_count; ++i)
    {
        label_stream << std::hex << std::setw(HEX_BYTE_WIDTH) << std::setfill('0') << static_cast<int>(public_key[i]);
    }

    return label_stream.str();
}

