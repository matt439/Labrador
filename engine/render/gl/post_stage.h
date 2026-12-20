#pragma once

#include "engine/render/gl/backend.h"

#include <initializer_list>

namespace labrador
{
	// Backend-private GL shader/program helpers shared by the sprite renderer
	// and the post stage.
	GLuint compile_gl_shader(GLenum stage,
		std::initializer_list<const char*> sources, const char* what);

	// Deletes a shader name on every exit path. Linked programs keep what they
	// need, so deleting after link leaves no shader leaked.
	struct GlShaderOwner
	{
		explicit GlShaderOwner(GLuint shader) : name(shader) {}
		~GlShaderOwner() { glDeleteShader(this->name); }

		GlShaderOwner(const GlShaderOwner&) = delete;
		GlShaderOwner& operator=(const GlShaderOwner&) = delete;

		GLuint name = 0;
	};

	void link_gl_program(GLuint& program, const char* what);

	Renderer::Impl::MaterialProgram create_gl_material_program(
		const char* prelude, const MaterialSource& source);
}
