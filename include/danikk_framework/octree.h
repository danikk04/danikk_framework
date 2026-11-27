#pragma once

#include <cstddef>
#include <cstdint>
#include <cassert>
#include <type_traits>

#include <danikk_framework/array.h>
#include <danikk_framework/dynamic_array.h>
#include <danikk_framework/glm.h>

namespace danikk_framework
{
	/** @brief Shared geometry and child links for one cell in a 3D octree. */
	template<typename node_id_t = uint32_t>
	struct OctreeNode
	{
		/** @brief Sentinel used for missing child and root IDs. */
		static constexpr node_id_t invalid_node_id = static_cast<node_id_t>(-1);

		/** @brief Center of this cubic cell. */
		glm::dvec3 center = glm::dvec3(0.0);
		/** @brief IDs of the eight octants, or invalid_node_id for an absent child. */
		node_id_t children[8] = {
			invalid_node_id, invalid_node_id, invalid_node_id, invalid_node_id,
			invalid_node_id, invalid_node_id, invalid_node_id, invalid_node_id};
		/** @brief Whether any child octant has been allocated. */
		bool hasChildren() const
		{
			for(node_id_t child_id : children)
				if(child_id != invalid_node_id) return true;
			return false;
		}
	};

	/** @brief Contiguous, index-addressed storage and topology operations for a 3D octree. */
	template<typename node_t, typename node_id_t = uint32_t>
	class Octree
	{
		static_assert(std::is_base_of_v<OctreeNode<node_id_t>, node_t>,
			"Octree node types must derive from OctreeNode<node_id_t>");

	public:
		using Node = node_t;
		using NodeId = node_id_t;
		static constexpr NodeId invalid_node_id = OctreeNode<NodeId>::invalid_node_id;
		static constexpr size_t maximum_iterator_depth = 128;

		/** @brief Depth-first iterator over allocated nodes, carrying depth in its traversal stack. */
		class Iterator
		{
			struct Frame
			{
				NodeId node_id = invalid_node_id;
				uint32_t depth = 0;
				uint8_t next_child_index = 0;
			};

			const Octree* tree = nullptr;
			Array<Frame, maximum_iterator_depth> frames;

			void seekNext()
			{
				while(frames.size() > 0)
				{
					Frame& frame = frames.last();
					const Node& node = tree->nodes[frame.node_id];
					while(frame.next_child_index < 8)
					{
						const NodeId child_id = node.children[frame.next_child_index++];
						if(child_id == invalid_node_id || child_id >= tree->nodes.size())
						{
							continue;
						}
						Frame child_frame;
						child_frame.node_id = child_id;
						child_frame.depth = frame.depth + 1;
						if(frames.size() >= frames.capacity())
						{
							frames.clear();
							return;
						}
						frames.push(child_frame);
						return;
					}
					frames.pop();
				}
			}

		public:
			Iterator() = default;

			explicit Iterator(const Octree* tree, bool is_end) : tree(tree)
			{
				if(!is_end && tree != nullptr && tree->root_id != invalid_node_id
					&& tree->root_id < tree->nodes.size())
				{
					Frame root_frame;
					root_frame.node_id = tree->root_id;
					frames.push(root_frame);
				}
			}

			NodeId operator*() const
			{
				const size_t frame_count = frames.size();
				if(frame_count == 0)
				{
					return invalid_node_id;
				}
				return frames.data()[frame_count - 1].node_id;
			}

			uint32_t depth() const
			{
				const size_t frame_count = frames.size();
				if(frame_count == 0)
				{
					return 0;
				}
				return frames.data()[frame_count - 1].depth;
			}

			const Node& node() const
			{
				const size_t frame_count = frames.size();
				assert(frame_count > 0);
				return tree->nodes[frames.data()[frame_count - 1].node_id];
			}

			Iterator& operator++()
			{
				seekNext();
				return *this;
			}

			bool operator==(const Iterator& other) const
			{
				return tree == other.tree && frames.size() == other.frames.size()
					&& (frames.isEmpty() || (frames.last().node_id == other.frames.last().node_id
						&& frames.last().depth == other.frames.last().depth
						&& frames.last().next_child_index == other.frames.last().next_child_index));
			}

			bool operator!=(const Iterator& other) const
			{
				return !(*this == other);
			}

			/** @brief Skips all descendants of the current node and continues at its next sibling. */
			void skipNode()
			{
				if(frames.isEmpty())
				{
					return;
				}
				frames.pop();
				seekNext();
			}

			/** @brief Descends directly to one child and excludes its siblings from this traversal. */
			bool descendToChild(uint8_t child_index)
			{
				if(frames.isEmpty() || child_index >= 8)
				{
					return false;
				}
				const NodeId child_id = node().children[child_index];
				if(child_id == invalid_node_id || child_id >= tree->nodes.size())
				{
					return false;
				}
				frames.last().next_child_index = 8;
				Frame child_frame;
				child_frame.node_id = child_id;
				child_frame.depth = frames.last().depth + 1;
				if(frames.size() >= frames.capacity())
				{
					return false;
				}
				frames.push(child_frame);
				return true;
			}
		};

		/** @brief All node payloads and topology, stored contiguously and referenced by index. */
		DynamicArray<Node> nodes;
		/** @brief Root node ID, or invalid_node_id when the tree has no root. */
		NodeId root_id = invalid_node_id;

		/** @brief Starts a depth-first traversal at the current root. */
		Iterator begin() const
		{
			return Iterator(this, false);
		}

		/** @brief Returns the depth-first traversal end sentinel. */
		Iterator end() const
		{
			return Iterator(this, true);
		}

		/** @brief Appends a leaf node with the supplied center. */
		NodeId appendNode(const glm::dvec3& center)
		{
			if(nodes.size() >= static_cast<size_t>(invalid_node_id)) return invalid_node_id;
			const NodeId node_id = static_cast<NodeId>(nodes.size());
			Node& node = nodes.pushCtor();
			node.center = center;
			return node_id;
		}

		/** @brief Creates a root node if the tree is currently empty. */
		NodeId createRoot(const glm::dvec3& center)
		{
			if(root_id != invalid_node_id) return root_id;
			root_id = appendNode(center);
			return root_id;
		}

		/** @brief Creates all eight half-size children of a leaf node. */
		bool splitNode(NodeId parent_id, double parent_half_extent)
		{
			if(parent_id >= nodes.size()) return false;
			if(nodes[parent_id].hasChildren()) return true;
			if(nodes.size() > static_cast<size_t>(invalid_node_id) - 8) return false;

			const size_t original_node_count = nodes.size();
			const glm::dvec3 parent_center = nodes[parent_id].center;
			const double child_half_extent = parent_half_extent * 0.5;
			NodeId child_ids[8];
			for(uint8_t index = 0; index < 8; ++index)
			{
				const glm::dvec3 offset(
					(index & 1) ? child_half_extent : -child_half_extent,
					(index & 2) ? child_half_extent : -child_half_extent,
					(index & 4) ? child_half_extent : -child_half_extent);
				child_ids[index] = appendNode(parent_center + offset);
				if(child_ids[index] == invalid_node_id)
				{
					nodes.resize(original_node_count);
					return false;
				}
			}
			for(uint8_t index = 0; index < 8; ++index)
				nodes[parent_id].children[index] = child_ids[index];
			return true;
		}

		/** @brief Wraps the current root in a sparse parent, preserving its octant. */
		NodeId wrapRoot(const glm::dvec3& center, uint8_t old_root_child_index)
		{
			if(old_root_child_index >= 8 || root_id == invalid_node_id) return invalid_node_id;
			const NodeId old_root_id = root_id;
			const NodeId new_root_id = appendNode(center);
			if(new_root_id == invalid_node_id) return invalid_node_id;
			nodes[new_root_id].children[old_root_child_index] = old_root_id;
			root_id = new_root_id;
			return new_root_id;
		}

		/** @brief Clears node storage and resets the root while retaining array capacity. */
		void clear()
		{
			nodes.clear();
			root_id = invalid_node_id;
		}
	};
}
