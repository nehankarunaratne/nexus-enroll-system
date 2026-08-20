import React, { createContext, useState, useEffect } from 'react';
import api from '../api/api';

export const AuthContext = createContext();

export const AuthProvider = ({ children }) => {
    const [user, setUser] = useState(null);
    const [loading, setLoading] = useState(true);

    useEffect(() => {
        const checkAuth = async () => {
            const token = localStorage.getItem('token');
            const role = localStorage.getItem('role');
            const id = localStorage.getItem('id');
            if (token && role && id) {
                setUser({ token, role, id });
            }
            setLoading(false);
        };
        checkAuth();
    }, []);

    const login = async (userId, password) => {
        const data = await api.post('/api/auth/login', { userId, password });
        localStorage.setItem('token', data.token);
        
        // Decoding token to get role and id
        const payload = JSON.parse(atob(data.token.split('.')[1]));
        const role = payload.role;
        const id = payload.id;
        localStorage.setItem('role', role);
        localStorage.setItem('id', id);
        setUser({ token: data.token, role, id });
    };

    const logout = () => {
        localStorage.clear();
        setUser(null);
    };

    return (
        <AuthContext.Provider value={{ user, login, logout, loading }}>
            {children}
        </AuthContext.Provider>
    );
};
